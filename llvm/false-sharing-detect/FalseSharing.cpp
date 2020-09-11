/*
 *  Instrument CUDA source with calls to umap runtime 
 */

#include "clang/Driver/Options.h"
#include "clang/AST/AST.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/ASTConsumer.h"
#include "clang/ASTMatchers/ASTMatchers.h"
#include "clang/AST/RecursiveASTVisitor.h"
#include "clang/Frontend/ASTConsumers.h"
#include "clang/Frontend/FrontendActions.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Tooling/CommonOptionsParser.h"
#include "clang/Tooling/Tooling.h"
#include "clang/Rewrite/Core/Rewriter.h"
#include<fstream>

using namespace std;
using namespace clang;
using namespace clang::driver;
using namespace clang::tooling;
using namespace llvm;

Rewriter rewriter;
int numFunctions = 0;
int managed_spaces = 0;
unsigned kernels = 0;
unsigned instrumented_src_lines = 0;

// llvm gives back positiion last - 1 with getEndLoc and also doesn't give back semi-colon
unsigned stmt_offset_adjustment = 2;

// info on each managed space in this source 
std::vector<string> managed_spaces_global_table;

// info on each kernel launch in this source file 
std::vector<std::vector<unsigned>> kernel_call_table;

// all instrumented code bracketed with these comment lines 
const string begin_instrument_comment = "\n/**** BEGIN CODE INSERTED BY AUTOFS  ****/";
const string end_instrument_comment = "\n/**** END CODE INSERTED BY AUTOFS  ****/\n";

// TODO: pass this as a command-line argument to this libtool */
const string UMAP_INCLUDE_PATH = "/home/Faculty/aq10/Raptor/src";

static llvm::cl::OptionCategory MyToolCategory("false-sharing-detect options");

int lookuptable(std::vector<string> &table, string name) {
  for (unsigned int i = 0; i < table.size(); i++) {
    if (table[i] == name)
      return i;
  }
  return -1;
}

class KernelArgVisitor : public RecursiveASTVisitor<KernelArgVisitor> {
private:
  ASTContext *astContext; // used for getting additional AST info

public:
  explicit KernelArgVisitor(ASTContext *context) 
    : astContext(context) // initialize private members
  {
    rewriter.setSourceMgr(astContext->getSourceManager(), astContext->getLangOpts());
  }
  
  virtual bool VisitDeclRefExpr(DeclRefExpr *var_ref) {

    ValueDecl* decl = var_ref->getDecl();
    if (decl) {
      string alloc_name = decl->getDeclName().getAsString();
      int index = lookuptable(managed_spaces_global_table, alloc_name);
      if (index >= 0)
    	kernel_call_table[kernels].push_back(index);
    }
    return true;
  };

  virtual bool VisitMemberExpr(MemberExpr *var_ref) {

    ValueDecl* decl = var_ref->getMemberDecl();
    if (decl) {
      string alloc_name = decl->getDeclName().getAsString();
      int index = lookuptable(managed_spaces_global_table, alloc_name);
      if (index >= 0)
    	kernel_call_table[kernels].push_back(index);
    }
    return true;
  };
  
};

class FSVisitor : public RecursiveASTVisitor<FSVisitor> {
private:
  ASTContext *astContext; // used for getting additional AST info
  
public:

  void insert_global_decls(FunctionDecl *func) {
    string umap_header = "\n#include<" + UMAP_INCLUDE_PATH + "/umap.h>";
    string umap_decl = "\num_map map;";
    string id_decl = "\nunsigned alloc_ID = 0;";
    string global_decls = begin_instrument_comment +
      umap_header + umap_decl + id_decl + 
      end_instrument_comment + "\n";
    FullSourceLoc loc = astContext->getFullLoc(func->getBeginLoc());                                               
    loc = loc.getFileLoc();
#ifdef DEBUG
    if (loc.isValid())
      llvm::outs() << "Function " << func->getQualifiedNameAsString() << " allocation at "
    		   << loc.getSpellingLineNumber() << ":"                                                      
    		   << loc.getSpellingColumnNumber() << "\n";                                                  
#endif
    rewriter.InsertTextAfter(loc, global_decls); 
    instrumented_src_lines = instrumented_src_lines + 7; 
  }
  
  void insert_stmt_map_dump(ReturnStmt *ret) {
    const string map_dump_stmt = "\nmap.dump(false);";
    rewriter.InsertText(ret->getBeginLoc(), begin_instrument_comment
			+ map_dump_stmt + end_instrument_comment, true, true); 
    instrumented_src_lines = instrumented_src_lines + 5; 
    return;
  }

  void insert_stmt_to_update_gpu_access(CUDAKernelCallExpr* kernel) {
    KernelArgVisitor *visitor = new KernelArgVisitor(astContext); 
    visitor->TraverseStmt(kernel);

    string gpu_access_update_stmts = "";
    for (unsigned int i = 0; i < kernel_call_table[kernels].size(); i++) 
      gpu_access_update_stmts += "\nmap.update_gpu_access(" +
	std::to_string(kernel_call_table[kernels][i]) + ");"; 

    gpu_access_update_stmts = "\n" + begin_instrument_comment
      + gpu_access_update_stmts + end_instrument_comment;

    FullSourceLoc FullLocation = astContext->getFullLoc((kernel->getEndLoc()).getLocWithOffset(stmt_offset_adjustment));
    rewriter.InsertText(FullLocation, gpu_access_update_stmts, true, true); 

    ofstream kernel_src_lines;
    kernel_src_lines.open("ranges.in");
    if (FullLocation.isValid()) 
      kernel_src_lines << FullLocation.getSpellingLineNumber() + instrumented_src_lines << "\n"; 
    kernel_src_lines.close();
    
    // two lines for comments and one for each space accessed by GPU
    instrumented_src_lines = instrumented_src_lines + 4 + kernel_call_table[kernels].size(); 

    return;
  }

  void insert_stmts_for_umap_construction(CallExpr *call) {
    Expr *managed_ptr = call->getArg(0);
    Expr *alloc_size = call->getArg(1);
    if (UnaryOperator *op = dyn_cast<UnaryOperator>(managed_ptr)) {
      Expr *sub_expr = op->getSubExpr();
      ValueDecl* decl;
      if (DeclRefExpr *ref_expr = dyn_cast<DeclRefExpr>(sub_expr))
	decl = ref_expr->getDecl();
      if (MemberExpr *ref_expr = dyn_cast<MemberExpr>(sub_expr))
	decl = ref_expr->getMemberDecl();

      string alloc_name = decl->getDeclName().getAsString();
      managed_spaces_global_table.push_back(alloc_name);
      managed_spaces++;
      StringRef size = Lexer::getSourceText(CharSourceRange(alloc_size->getSourceRange(), true),
					    astContext->getSourceManager(),
					    astContext->getLangOpts());
	
      string begin_stmt = "\nfloat *begin_" + alloc_name + " = " + alloc_name + ";";
      // declare __size when we encounter first managed space in this source 
      string end_stmt;
      if (managed_spaces == 1)
	end_stmt = "\nunsigned long __size = " + size.str() + ";";
      else
	end_stmt = "\n__size = " + size.str() + ";";
      
      const string ID = "alloc_ID";
      string update_stmt = "\nmap.update(" + ID + ", " + "begin_" + alloc_name + ", __size);";
      string inc_stmt = "\n" + ID + "++;";
      string range_stmts = "\n" + begin_instrument_comment +
	begin_stmt + end_stmt + update_stmt + inc_stmt
	+ end_instrument_comment;
      rewriter.InsertText(astContext->getFullLoc((call->getEndLoc()).getLocWithOffset(stmt_offset_adjustment)),
			  range_stmts, true, true); 
      instrumented_src_lines = instrumented_src_lines + 8; 
    }
  }


  explicit FSVisitor(CompilerInstance *CI) 
      : astContext(&(CI->getASTContext())) {
    rewriter.setSourceMgr(astContext->getSourceManager(), astContext->getLangOpts());
  }
  
  virtual bool VisitFunctionDecl(FunctionDecl *func) {
    if (numFunctions == 0)
      insert_global_decls(func);
    numFunctions++;
    return true;
  }
  
  virtual bool VisitCallExpr(CallExpr *call) {
    FunctionDecl *callee_decl =  dyn_cast<FunctionDecl>(call->getCalleeDecl());
    string callee_name = callee_decl->getNameInfo().getName().getAsString();
    if (callee_name == "cudaMallocManaged")
      insert_stmts_for_umap_construction(call);
    return true;
  }

  virtual bool VisitCUDAKernelCallExpr(CUDAKernelCallExpr *kernel_call) {
    std::vector<unsigned> args;
    kernel_call_table.push_back(args);
    insert_stmt_to_update_gpu_access(kernel_call);
    kernels++;
    return true;
  }


  // virtual bool VisitReturnStmt(ReturnStmt *ret) {
  //   insert_stmt_map_dump(ret);
  //   return true;
  // }
  
};



class FSASTConsumer : public ASTConsumer {
private:
    FSVisitor *visitor; // doesn't have to be private

public:
  explicit FSASTConsumer(CompilerInstance *CI)
    : visitor(new FSVisitor(CI)) { }

  virtual void HandleTranslationUnit(ASTContext &Context) {
    //  virtual bool HandleTopLevelDecl(DeclGroupRef DR) {
    SourceManager& SM = Context.getSourceManager();
    auto Decls = Context.getTranslationUnitDecl()->decls();
    for (auto &Decl : Decls) {
      const auto& FileID = SM.getFileID(Decl->getLocation());
      if (FileID != SM.getMainFileID())
	continue;
      
      /* we can use ASTContext to get the TranslationUnitDecl, which is
       a single Decl that collectively represents the entire source file */
      //    visitor->TraverseDecl(Context.getTranslationUnitDecl());
      visitor->TraverseDecl(Decl);
    }
    // for(DeclGroupRef::iterator b = DR.begin(), e = DR.end(); b!=e; b++) {
    //   Decl *D = *b;    
    //   // only traverse the main function; all we need for instrumentation 
    //   if (FunctionDecl *func = dyn_cast<FunctionDecl>(D)) {
    // 	string funcName = func->getNameInfo().getName().getAsString();
    // 	if (funcName == "Phi") 
    // 	  insert_global_decls(func);
    // 	if (funcName == "Run" || funcName == "Initialize") {
    // 	  errs() << funcName << "\n";
    // 	  visitor->TraverseDecl(D);
    // 	}
    //   }
    // }
    return;
  }

  // // override this to call our FSVisitor on the entire source file
  // virtual void HandleTranslationUnit(ASTContext &Context) {
  //   /* we can use ASTContext to get the TranslationUnitDecl, which is
  //      a single Decl that collectively represents the entire source file */
  //   visitor->TraverseDecl(Context.getTranslationUnitDecl());
  // }
  
};



class FSFrontendAction : public ASTFrontendAction {
public:
  virtual std::unique_ptr<ASTConsumer> CreateASTConsumer(clang::CompilerInstance &CI,
							 llvm::StringRef file) {
    // pass CI pointer to ASTConsumer
    return std::unique_ptr<ASTConsumer>(new FSASTConsumer(&CI)); 
  }
};



int main(int argc, const char **argv) {
  // parse the command-line args passed to your code
  CommonOptionsParser op(argc, argv, MyToolCategory);        
  // create a new Clang Tool instance (a LibTooling environment)
  ClangTool Tool(op.getCompilations(), op.getSourcePathList());


  // run the Clang Tool, creating a new FrontendAction
  int result = Tool.run(newFrontendActionFactory<FSFrontendAction>().get());
  
  // print out the rewritten source code ("rewriter" is a global var.)
  rewriter.getEditBuffer(rewriter.getSourceMgr().getMainFileID()).write(errs());
  //  llvm::outs() << instrumented_src_lines << "\n"; 
  return result;
}


