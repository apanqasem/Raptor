/*
 * Copyright 2002-2019 Intel Corporation.
 * 
 * This software is provided to you as Sample Source Code as defined in the accompanying
 * End User License Agreement for the Intel(R) Software Development Products ("Agreement")
 * section 1.L.
 * 
 * This software and the related documents are provided as is, with no express or implied
 * warranties, other than those that are expressly stated in the License.
 */

/*
 *  This file contains an ISA-portable PIN tool for tracing memory accesses.
 */

#include<iostream>
#include<stdio.h>
#include<vector>
#include "pin.H"

using std::endl;
using std::cout;
using std::cerr;
using std::string;

const unsigned int MAX_FUNC_NAME = 256;

FILE * trace;

struct func_info {
  string name;
  int kernel_src_line;
};

int is_candidate(string func_name, std::vector<struct func_info>* candidate_funcs) {
  for (unsigned i = 0; i < candidate_funcs->size(); i++) {
    if (func_name == (*candidate_funcs)[i].name)
      return i;
  }
  return -1;
}

bool read_func_names(FILE* infile, std::vector<struct func_info>& all_func_info) {
  
  char *func = (char *) malloc(sizeof(char) * MAX_FUNC_NAME);
  int kernel_src_line;
  while (fscanf(infile, "%s%d", func, &kernel_src_line) != EOF) {
    std::string func_str(func);
    struct func_info this_func_info;
    this_func_info.name = func_str;
    this_func_info.kernel_src_line = kernel_src_line;
    all_func_info.push_back(this_func_info);
  }
  return true;
}

// print a memory read record
VOID RecordMemRead(VOID * ip, VOID * addr) {
  fprintf(trace,"%p R\n", addr);
}

// print a memory write record
VOID RecordMemWrite(VOID * ip, VOID * addr) {
    fprintf(trace,"%p W\n", addr);
}

bool containsFuncName(const char *real_name, string sym_name) {
  return (sym_name.find(real_name) != string::npos);
}

  
// Pin calls this function every time a new rtn is executed
VOID Routine(RTN rtn, VOID *candidate_funcs) {
    
  string func_name;
  func_name = PIN_UndecorateSymbolName(RTN_Name(rtn), UNDECORATION_NAME_ONLY); 
  int index = is_candidate(func_name, (std::vector<struct func_info>*) candidate_funcs);
  if (index >= 0) {
    int target_src_line = (* ((std::vector<struct func_info>*) candidate_funcs))[index].kernel_src_line; 

    RTN_Open(rtn);
    	
    // for each instruction of the routine
    for (INS ins = RTN_InsHead(rtn); INS_Valid(ins); ins = INS_Next(ins)) {
      string filename;    // source file name.
      INT32 line = 0;     // line number within the file.
      PIN_GetSourceLocation(INS_Address(ins), NULL, &line, &filename);
      if (line > target_src_line) { 
    	UINT32 memOperands = INS_MemoryOperandCount(ins);

    	// iterate over each memory operand of the instruction.
    	for (UINT32 memOp = 0; memOp < memOperands; memOp++) {
    	  if (INS_MemoryOperandIsRead(ins, memOp)) {
    	    INS_InsertPredicatedCall(
    				     ins, IPOINT_BEFORE, (AFUNPTR)RecordMemRead,
    				     IARG_INST_PTR,
    				     IARG_MEMORYOP_EA, memOp,
    				     IARG_END);
    	  }
    	  // Note that in some architectures a single memory operand can be 
    	  // both read and written (for instance incl (%eax) on IA-32)
    	  // In that case we instrument it once for read and once for write.
    	  if (INS_MemoryOperandIsWritten(ins, memOp)) {
    	    INS_InsertPredicatedCall(
    				     ins, IPOINT_BEFORE, (AFUNPTR)RecordMemWrite,
    				     IARG_INST_PTR,
    				     IARG_MEMORYOP_EA, memOp,
    				     IARG_END);
    	  }
    	}
      }	  
    }
    RTN_Close(rtn);
  }
}


VOID Fini(INT32 code, VOID *v) {
  fclose(trace);
}

/* ===================================================================== */
/* Print Help Message                                                    */
/* ===================================================================== */
   
INT32 Usage() {
    PIN_ERROR( "This Pintool prints a trace of Managed Memory Pages accessed by CPU\n" 
              + KNOB_BASE::StringKnobSummary() + "\n");
    return -1;
}

int main(int argc, char *argv[]) {
    // Initialize pin & symbol manager
    PIN_InitSymbols();
    if (PIN_Init(argc, argv)) return Usage();

    trace = fopen("cpu_mem_trace.out", "w");

    // TODO: should come from command-line 
    string infile_name = "instrument_funcs.out";
    FILE* infile = fopen(infile_name.c_str(), "r");

    std::vector<struct func_info> all_func_info;
    if (infile) {
      if (!read_func_names(infile, all_func_info)) {
    	fprintf(stderr, "error reading input file %s. Exiting ..\n", infile_name.c_str());
    	exit(0);
      }
    }
    else {
    	fprintf(stderr, "could not open input file %s\n", infile_name.c_str());
    	exit(0);
    }
    

    // Register Routine to be called to instrument rtn
    void *ptr_to_func_info = &all_func_info;
    RTN_AddInstrumentFunction(Routine, ptr_to_func_info);

    PIN_AddFiniFunction(Fini, 0);

    fclose(infile);

    // Never returns
    PIN_StartProgram();
    
    return 0;
}
