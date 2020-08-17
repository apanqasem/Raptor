#include<stdio.h>
#include<stdlib.h>
#include<time.h>
#include<umap.h>

#include<iostream>
#include<fstream>
#include<string>

//#define DEBUG

using namespace std;

class mem_access {
public:
  mem_access();
  ~mem_access();
  void set_address(void *_addr) { addr = _addr; }
  void set_access(char _access_type) { access_type = _access_type; }

  void *get_address() { return addr; }
  char get_access() { return access_type; }
  void dump();
private:
  void *addr;
  char access_type;
};


mem_access::mem_access() {
  addr = NULL;
  access_type = 'z';
}

mem_access::~mem_access() {}

void mem_access::dump() {
  printf("%p\t%c\n", addr, access_type);
}


class mem_trace {

public:
  mem_trace();
  ~mem_trace();

  unsigned long get_size() { return trace.size(); } 
  void *get_address(unsigned long i) { return trace[i].get_address(); }
  mem_access get_ref(unsigned long i) { return trace[i]; }

  void add(mem_access mem) { trace.push_back(mem); } 
  mem_access find_lowest_ref();
  mem_access find_highest_ref();
  
private:
  vector<mem_access> trace;
};

mem_trace:: mem_trace() {
}

mem_trace::~mem_trace() {
  trace.clear();
}

mem_access mem_trace::find_lowest_ref() {
  unsigned long lowest_index = 0;
  void *lowest_addr = trace[0].get_address();
  for (unsigned long i = 0; i < trace.size(); i++) {
    if (trace[i].get_address() < lowest_addr) {
      lowest_index = i;
      lowest_addr = trace[i].get_address();
    }
  }
  return trace[lowest_index];
}

mem_access mem_trace::find_highest_ref() {
  unsigned long highest_index = 0;
  void *highest_addr = trace[0].get_address();
  for (unsigned long i = 0; i < trace.size(); i++) {
    if (trace[i].get_address() > highest_addr) {
      highest_index = i;
      highest_addr = trace[i].get_address();
    }
  }
  return trace[highest_index];
}

void read_trace(string trace_file, mem_trace *trace) {
  ifstream input;
  input.open(trace_file.c_str(), ios::in);
  if (!input) {
    cerr << "Error opening file, exiting ...";
    exit(0);
  }
  
  mem_access mem;
  void *addr;
  char access_type;

  int i = 0;
  while (input >> addr) {
    if (!(input >> access_type)) {
      cerr << "Error reading file R/W access";
      exit(0);
    }  
    mem.set_address(addr);
    mem.set_access(access_type);
    trace->add(mem);
  }
  input.close();
  return;
}

um_map read_map(string um_map_file) {

  ifstream input;
  input.open(um_map_file.c_str(), ios::in);
  if (!input) {
    cerr << "Error opening file, exiting ...";
    exit(0);
  }

  um_map um;
  void *addr;
  if (!(input >> addr)) {
    cerr << "Error reading file contents";
    exit(0);
  }  
  um.set_global_begin((unsigned long) addr);
  if (!(input >> addr)) {
    cerr << "Error reading file contents";
    exit(0);
  }  
  um.set_global_end((unsigned long) addr);
  unsigned spaces;
  if (!(input >> spaces)) {
    cerr << "Error reading file contents";
    exit(0);
  }  

  for (unsigned int i = 0; i < spaces; i++) {
    um_space this_space(i);
    if (!(input >> addr)) {
      cerr << "Error reading begin addr";
      exit(0);
    }  
    this_space.set_begin((unsigned long) addr);
    if (!(input >> addr)) {
      cerr << "Error reading end addr";
      exit(0);
    }  
    this_space.set_end((unsigned long) addr);
    if (!(input >> addr)) {
      cerr << "Error reading GPU begin" << endl;
      exit(0);
    }  
    this_space.set_gpu_begin((unsigned long) addr);
    if (!(input >> addr)) {
      cerr << "Error reading GPU end";
      exit(0);
    }  
    this_space.set_gpu_end((unsigned long) addr);

    unsigned page_index;
    if (!(input >> page_index)) {
      cerr << "Error reading file contents";
      exit(0);
    }
    this_space.set_begin_page_index(page_index);
    if (!(input >> page_index)) {
      cerr << "Error reading file contents";
      exit(0);
    }  
    this_space.set_end_page_index(page_index);

    um.add_space(this_space);
  }

  
  input.close();
  return um;
}

bool ref_in_page(void *_ref, void* _page) {
  unsigned long ref = (unsigned long) _ref;
  unsigned long page = (unsigned long) _page;

  return (ref >= page) && (ref <= (page + BASE_PAGE_END_ADDRESS));
}

void map_cpu_refs_to_fs_candidates(void *page_addr, mem_trace *trace, mem_trace *cpu_refs) {
  unsigned long num_refs = trace->get_size();
  for (unsigned long i = 0; i < num_refs; i++) {
    void *ref = trace->get_address(i);
    if (ref_in_page(ref, page_addr))
      cpu_refs->add(trace->get_ref(i));
  }
}

int main() {

  
  um_map um;
  um = read_map("umap.out");
  um.calculate_padding();
  um.mark_fs_candidates();
#ifdef DEBUG
  um.dump(true);
#endif

  mem_trace trace;
  read_trace("pinatrace.out", &trace);
#ifdef DEBUG
  printf("%lu\n", trace.get_size());
#endif

  unsigned fs_count = 0;
  std::vector<um_page> candidates = um.get_candidates();
#ifdef DEB UG
  for (unsigned int i = 0; i < candidates.size(); i++) {
    unsigned page_index = um.get_page_index(candidates[i].get_base_addr());
    printf("candidate page index = %u\n", page_index);
  }
#endif
  for (unsigned int i = 0; i < candidates.size(); i++) {
    mem_trace cpu_refs;
    map_cpu_refs_to_fs_candidates((void *) candidates[i].get_base_addr(), &trace, &cpu_refs);

#ifdef DEBUG
      printf("%lu\n", cpu_refs.get_size());
      for (unsigned int i = 0; i < cpu_refs.get_size(); i++)
	cpu_refs.get_ref(i).dump();
#endif
    // no false sharing for this candidate if CPU refs is empty 
    if (cpu_refs.get_size() > 0) {

      // we have an FS candidate because of prefetching effects 
      // *** doesn't seem to happen anymore - check 
      //     if (candidates[i].get_gpu_end() == BASE_PAGE_END_ADDRESS) {
      //       candidates[i].dump(false);
      //     }
      //     else {
      if (candidates[i].get_gpu_end() != BASE_PAGE_END_ADDRESS) {
	void *lowest = cpu_refs.find_lowest_ref().get_address();
	void *highest = cpu_refs.find_highest_ref().get_address();
	
	// address is begining position of data item
	// want the end address of the last data item accessed
	// incrementing by void size (4 bytes);
	// TODO: increment should be data type specific
	highest = highest + (SIZEOF_DATA_TYPE - 1);     
	candidates[i].set_cpu_begin((unsigned long) lowest);
	candidates[i].set_cpu_end((unsigned long) highest);
	if (!candidates[i].overlap()) {
	  fs_count++;
	  //	  printf("***FALSE SHARING***\n");
	  candidates[i].dump(false);
	}
      }
    }
  }
  if (fs_count == 0)
    printf("NONE");
  return 0;
}
