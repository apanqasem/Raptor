#include<umap.h>
#include<stdio.h>
#include<iostream>

using namespace std;

um_page::um_page() {
  gpu_begin_addr = INVALID_OFFSET;
  gpu_end_addr = INVALID_OFFSET; 
  cpu_begin_addr = INVALID_OFFSET; 
  cpu_end_addr = INVALID_OFFSET;   
  base_addr = 0;
  pre_live_range.begin = -1;
  pre_live_range.end = -1;
  post_live_range.begin = -1;
  post_live_range.end = -1;
}

um_page::um_page(ADDR addr) {
  gpu_begin_addr = INVALID_OFFSET;
  gpu_end_addr = INVALID_OFFSET; 
  cpu_begin_addr = INVALID_OFFSET; 
  cpu_end_addr = INVALID_OFFSET;   
  base_addr = addr;
  pre_live_range.begin = -1;
  pre_live_range.end = -1;
  post_live_range.begin = -1;
  post_live_range.end = -1;
}

um_page::~um_page() {}

void um_page::set_pre_live_range(int begin, int end) {
  pre_live_range.begin = begin;
  pre_live_range.end = end;
}

void um_page::set_post_live_range(int begin, int end) {
  post_live_range.begin = begin;
  post_live_range.end = end;
}

void um_page::dump(bool verbose) {
  if (verbose) {
    printf("base address: %p\n", (void *) base_addr);
    printf("UM page index: %u\n", index);

    if (gpu_begin_addr != INVALID_OFFSET)
      printf("gpu_begin_addr: %u\n", gpu_begin_addr);
    else
      printf("gpu_begin_addr: none\n");

    if (gpu_end_addr != INVALID_OFFSET)
      printf("gpu_end_addr: %u\n", gpu_end_addr);
    else
      printf("gpu_end_addr: none\n");

    if (cpu_begin_addr != INVALID_OFFSET)
      printf("cpu_begin_addr: %u\n", cpu_begin_addr);
    else
      printf("cpu_begin_addr: none\n");

    if (cpu_end_addr != INVALID_OFFSET)
      printf("cpu_end_addr: %u\n", cpu_end_addr);
    else
      printf("cpu_end_addr: none\n");
    if (pre_live_range.end == END_OF_PROG) 
      printf("pre live range: %d -> EOF\n", pre_live_range.begin);
    else
      printf("pre live range: %d -> %d\n", pre_live_range.begin, pre_live_range.end);

    if (post_live_range.end == END_OF_PROG) 
      printf("post live range: %d -> EOF\n", post_live_range.begin);
    else
      printf("post live range: %d -> %d\n", post_live_range.begin, post_live_range.end);
  }
  else {
    printf("%p,", (void *) base_addr);
    printf("%u,", index);

    if (gpu_begin_addr != INVALID_OFFSET)
      printf("%u,", gpu_begin_addr);
    else
      printf("none,");

    if (gpu_end_addr != INVALID_OFFSET)
      printf("%u,", gpu_end_addr);
    else
      printf("none,");

    if (cpu_begin_addr != INVALID_OFFSET)
      printf("%u,", cpu_begin_addr);
    else
      printf("none,");

    if (cpu_end_addr != INVALID_OFFSET)
      printf("%u,", cpu_end_addr);
    else
      printf("none,");

    if (pre_live_range.end == END_OF_PROG) 
      printf("%d:EOF\n", pre_live_range.begin);
    else 
      printf("%d:%d,", pre_live_range.begin, pre_live_range.end);

    if (post_live_range.end == END_OF_PROG) 
      printf("%d:EOF\n", post_live_range.begin);
    else
      printf("%d:%d\n", post_live_range.begin, post_live_range.end);
      
  }
}

bool um_page::overlap() {

  if (cpu_begin_addr > gpu_end_addr)
    return false;
  if (cpu_end_addr < gpu_begin_addr)
    return false;

  return true;
}

fs_page::fs_page() {
  kernel = -1;
}

fs_page::~fs_page() {}

void fs_page::set_kernel(int _kernel) {
  kernel = _kernel;
  return;
}

int fs_page::get_kernel() {
  return kernel;
}


void um_map::add_candidate(fs_page &page) {
  int kernel = page.get_kernel();
  unsigned global_index = page.get_index();
  int candidate_index = -1;
  for (unsigned i = 0; i < candidates.size(); i++) {
    if (candidates[i].size() > 0) {
      if (candidates[i][0].get_kernel() == kernel &&
	  candidates[i][0].get_index() == global_index) {
	candidate_index = i;
	break;
      }
    }
    else {
      fprintf(stderr, "Fatal Error: candidates vector not populated correctly\n");
      return;
    }
  }

  if (candidate_index < 0) { // need a new entry
    std::vector<fs_page> candidates_for_this_index;
    candidates_for_this_index.push_back(page);
    candidates.push_back(candidates_for_this_index);
  }
  else
    candidates[candidate_index].push_back(page);
  return;
}

um_space::um_space(unsigned _id) {
  id = _id;
  padding = 0;
}

um_space::~um_space() {}

ADDR um_space::get_access_record_addr(unsigned i, access_type access) {
  if (access == GPU_BEGIN) 
   return access_record[i].gpu_begin_addr; 
  if (access == GPU_END) 
   return access_record[i].gpu_end_addr; 
  fprintf(stderr, "Fatal Error: request for address of invalid access type. Exiting\n");
  exit(0);
}

void um_space::set_gpu_access_record(unsigned kernel, unsigned instance,
				     ADDR begin_addr, ADDR end_addr) {
  struct gpu_access_record this_access_record;
  this_access_record.gpu_begin_addr = begin_addr;
  this_access_record.gpu_end_addr = end_addr;
  this_access_record.kernel_id = kernel;
  this_access_record.kernel_instance = instance;
  
  access_record.push_back(this_access_record);
}


bool um_space::is_aligned_begin(ADDR addr) {
  return !((addr - begin_addr) % BASE_PAGE_SIZE);
}


bool um_space::access_record_matches_kernel(struct gpu_access_record access_record, kernel_call &kernel) {
  return (access_record.kernel_id == kernel.get_id() && 
	  access_record.kernel_instance == kernel.get_instance());
}

void um_space::get_access_range_for_kernel(kernel_call &kernel) {
  for (unsigned i = 0; i < access_record.size(); i++) {
    if (access_record_matches_kernel(access_record[i], kernel)) {
      struct access_range kernel_access_range;
      kernel_access_range.begin = access_record[i].gpu_begin_addr;
      kernel_access_range.end = access_record[i].gpu_end_addr;
      kernel_access_range.space = get_id();
      kernel.add_access_range(kernel_access_range);
      return;
    }
  }
  return;
}

void um_space::dump(FILE *outfile, bool verbose) {

  if (verbose) {
    fprintf(outfile, "[ALLOC:%d] Begin address: %p\n", id, (void *) get_begin());
    fprintf(outfile, "[ALLOC:%d] End address: %p\n", id, (void *) get_end());
    fprintf(outfile, "[ALLOC:%d] size: %lu bytes\n", id, get_size());
    fprintf(outfile, "[ALLOC:%d] number of pages: %u\n", id, get_page_count());
    fprintf(outfile, "[ALLOC:%d] begin page index: %u\n", id, get_begin_page_index());
    fprintf(outfile, "[ALLOC:%d] end page index: %u\n", id, get_end_page_index());
    fprintf(outfile, "[ALLOC:%d] padding: %u\n", id, get_padding());
  }
  else {
    /* address range for entire space */ 
    fprintf(outfile, "%p %p\n", (void *) get_begin(), (void *) get_end());
    fprintf(outfile, "%u %u\n", get_begin_page_index(), get_end_page_index());

    /* number of kernel instances in this space */
    fprintf(outfile, "%lu\n", access_record.size());

    for (unsigned i = 0; i < access_record.size(); i++) {
      ADDR gpu_begin = get_access_record_addr(i, GPU_BEGIN);
      ADDR gpu_end = get_access_record_addr(i, GPU_END);
      int kernel = get_access_record_kernel(i);
      int instance = get_access_record_instance(i);
      fprintf(outfile, "%d %d %p %p\n", kernel, instance,
	      (void *) gpu_begin, (void *) gpu_end);
    }
  }
}


um_map::um_map() {
  global_begin_addr = 0;
  global_end_addr = 0;
  interval_start = false;
}

um_map::~um_map() {
  pages.clear();
  spaces.clear();
}

unsigned um_map::get_global_page_offset() {
  if (pages.size() == 0)
    return 0;
  else 
    return pages.back().get_gpu_end();
} 

bool um_map::last_page_filled() {
  if (pages.size() == 0)
    return true;
  else 
    return (get_global_page_offset() == (BASE_PAGE_SIZE - 1));
}

bool um_map::spill_over_to_new_page(unsigned offset) {
  if (offset == 0)
    return false;
  if (last_page_filled())
    return true;
  if (offset + get_global_page_offset() > BASE_PAGE_SIZE - 1)
    return true;
  else
    return false;
}

bool um_map::page_is_marked(std::vector<um_page> &pages, unsigned page_index) {
  for (unsigned i = 0; i < pages.size(); i++) {
    if (page_index == get_page_index(pages[i].get_base_addr()))
      return true;
  }
  return false;
}

void um_map::dump(bool verbose) {

  FILE *outfile;
  outfile = fopen("umap.out", "w");
  if (verbose) {
    /* global properties */  
    fprintf(outfile, "[UM] begin address: %p\n", (void *) global_begin_addr);
    fprintf(outfile, "[UM] end address: %p\n", (void *) global_end_addr);
    fprintf(outfile, "[UM] size: %lu bytes\n", get_global_size());
    fprintf(outfile, "[UM] number of pages: %u\n", get_page_count());
    fprintf(outfile, "[UM] number of spaces: %lu\n", spaces.size());
    
    if (!candidates.size())
      fprintf(outfile, "No candidates for false sharing\n");
    else {
      for (unsigned int i = 0; i < candidates.size(); i++) {
	for (unsigned int j = 0; j < candidates[i].size(); j++)
	  fprintf(outfile, "[PAGE:%d] address: %p\n", candidates[i][j].get_index(),
		  (void *) candidates[i][j].get_base_addr());
	fprintf(stderr, "\n");
      }
    }
    for (unsigned int i = 0; i < spaces.size(); i++)
      spaces[i].dump(outfile, true);
  }
  else {
    fprintf(outfile, "%p %p\n", (void *) global_begin_addr, (void *) global_end_addr);

    fprintf(outfile, "%lu\n", spaces.size());
    for (unsigned int i = 0; i < spaces.size(); i++)
      spaces[i].dump(outfile, false);
  }
  fclose(outfile);
}

/* is addr aligned at the beginning of a page in the UM space */
bool um_map::is_aligned_begin(ADDR addr) {
  return !((addr - global_begin_addr) % BASE_PAGE_SIZE);
}

/* is addr aligned at the end of a page in the UM space */
bool um_map::is_aligned_end(ADDR addr, unsigned padding) {

  if (padding == 0) {
    /* offset within the page */
    ADDR end_offset = (addr - global_begin_addr) % BASE_PAGE_SIZE;

    //    printf("page offset for end addr: %lu\n", end_offset);

    /* if offset is between 4091-4095 then it is aligned */
    if ((end_offset <= (BASE_PAGE_END_OFFSET)) &&
	(end_offset > (BASE_PAGE_END_OFFSET - 4)))
      return true; 
    else
      return false;
  }
  else {
    ADDR end_offset = ((addr + padding) - global_begin_addr) % BASE_PAGE_SIZE;
    //    printf("page offset for end addr (with padding): %lu\n", end_offset);
    if (end_offset == BASE_PAGE_END_OFFSET)
      return true; 
    else
      return false;
  }
}

ADDR um_map::get_page_base_addr(ADDR addr) {
  ADDR norm_addr = addr - global_begin_addr;

  unsigned offset = (norm_addr % BASE_PAGE_SIZE);
  return (addr - offset);
}

unsigned um_map::get_page_index(ADDR addr) {
  ADDR norm_addr = addr - global_begin_addr;

  return (norm_addr / BASE_PAGE_SIZE);
}

void um_map::update_gpu_access(unsigned kernel, unsigned instance, void *gpu_begin_addr,
			       int begin_offset, int extent) {
  
  for (int i = spaces.size() - 1; i >= 0; i--) {
    if (spaces[i].get_begin() == (ADDR) gpu_begin_addr) {
      ADDR begin_addr = spaces[i].get_begin();
      begin_addr = begin_addr + begin_offset;
      ADDR end_addr = (begin_addr + extent) - 1;
      spaces[i].set_gpu_access_record(kernel, instance, begin_addr, end_addr);
      break;
    }
  }
}


void um_map::update_gpu_access(unsigned kernel, unsigned instance, void *gpu_begin_addr) {
  for (int i = spaces.size() - 1; i >= 0; i--) {
    if (spaces[i].get_begin() == (ADDR) gpu_begin_addr) {
      ADDR begin_addr = spaces[i].get_begin();
      ADDR end_addr = spaces[i].get_end();
      spaces[i].set_gpu_access_record(kernel, instance, begin_addr, end_addr);
      break;
    }
  }
}


void um_map::calculate_padding() {
#if 0  
  ADDR begin_addr_prev = spaces[0].get_begin();
  ADDR size_prev = spaces[0].get_size();
  for (unsigned int i = 1; i < spaces.size(); i++) {
    ADDR begin_addr_next = spaces[i].get_begin();
    ADDR offset = begin_addr_next - begin_addr_prev;
    unsigned padding = offset - size_prev;
    spaces[i - 1].set_padding(padding);
    spaces[i - 1].set_end(spaces[i - 1].get_end() + padding);
    begin_addr_prev = begin_addr_next;
    size_prev = spaces[i].get_size();
  }
  #endif
}
void um_map::merge_access_record_to_kernel_trace(std::vector<kernel_call> &trace) {
  for (unsigned i = 0; i < trace.size(); i++) {
    for (std::vector<um_space>::iterator space = spaces.begin() ; space != spaces.end(); space++)
      space->get_access_range_for_kernel(trace[i]);
  }
}


enum page_access_pattern um_map::calculate_page_access_pattern(kernel_call &kernel,
							       ADDR page_addr, int offset) {
    for (unsigned j = 0; j < kernel.spaces(); j++) {
      ADDR begin_addr = kernel.get_access_record_begin(j);
      //      ADDR begin_base_addr;
      //      begin_base_addr = get_page_base_addr(begin_addr);
      ADDR end_addr = kernel.get_access_record_end(j);
      //      ADDR end_base_addr;
      //      end_base_addr = get_page_base_addr(end_addr);

      //      printf ("space begin base addr: %p\n", (void *) page_addr);
      //      printf ("space begin base addr: %p\n", (void *) begin_base_addr);
      //      printf ("space end base addr: %p\n", (void *) end_base_addr);
      if (offset < 0) {
	offset = -offset;
	if (page_addr >= begin_addr && ((page_addr + offset - 1) <= end_addr))
	    return FULL;
      }
      else {
	if ((page_addr + offset + 1) >= begin_addr && (page_addr + BASE_PAGE_END_OFFSET) <= end_addr)
	  return FULL;
      }
    }
    return EMPTY;
}

enum page_access_pattern um_map::calculate_page_access_pattern(kernel_call &kernel,
							       ADDR page_addr, int begin_offset, int end_offset) {
  
  bool access_lower = false;
  if (begin_offset == 0)
    access_lower = true;
  bool access_higher = false;
  printf("begin offset max%d\n", begin_offset);
  printf("end offset max%d\n", end_offset);
  if (end_offset == BASE_PAGE_END_OFFSET) {
    access_higher = true;
  }
  for (unsigned j = 0; j < kernel.spaces(); j++) {
    ADDR begin_addr = kernel.get_access_record_begin(j);
    ADDR end_addr = kernel.get_access_record_end(j);
    
    if ((page_addr >= begin_addr) && ((page_addr + begin_offset - 1) <= end_addr))
      access_lower = true;
    
    if (((page_addr + end_offset + 1) >= begin_addr) && ((page_addr + BASE_PAGE_END_OFFSET) <= end_addr))
      access_higher = true;      
  }
  if (access_lower && access_higher)
    return FULL;
  return EMPTY;
}

int um_map::calculate_combined_pre_live_range(std::vector<kernel_call> &trace,
					       int kernel, ADDR page_addr, int begin_offset, int end_offset) {
  for (int i = kernel - 1; i >= 0; i--) {
    if (calculate_page_access_pattern(trace[i], page_addr, begin_offset, end_offset) == FULL)
      return i;
  }
  return 0;
}

int um_map::calculate_combined_post_live_range(std::vector<kernel_call> &trace,
					       int kernel, ADDR page_addr, int begin_offset, int end_offset) {
  for (unsigned i = kernel + 1; i < trace.size(); i++) {
    if (calculate_page_access_pattern(trace[i], page_addr, begin_offset, end_offset) == FULL)
      return i;
  }
  return END_OF_PROG;
}

int um_map::calculate_pre_live_range(std::vector<kernel_call> &trace,
				     int kernel, ADDR page_addr, int offset) {
  for (int i = kernel - 1; i >= 0; i--) {
    if (calculate_page_access_pattern(trace[i], page_addr, offset) == FULL)
      return i;
  }
  return 0;
}

int um_map::calculate_post_live_range(std::vector<kernel_call> &trace,
				      int kernel, ADDR page_addr, int offset) {
  for (unsigned i = kernel + 1; i < trace.size(); i++) {
    if (calculate_page_access_pattern(trace[i], page_addr, offset) == FULL)
      return i;
  }
  return END_OF_PROG;
}
  
void um_map::calculate_first_touch(std::vector<kernel_call> &trace) { 
  first_touch.resize(get_page_count());
  for (unsigned i = 0; i < first_touch.size(); i++)
    first_touch[i] = -1;

  for (unsigned i = 0; i < trace.size(); i++) {
    for (unsigned j = 0; j < trace[i].spaces(); j++) {
      ADDR begin_addr = trace[i].get_access_record_begin(j);
      ADDR base_addr;
      base_addr = get_page_base_addr(begin_addr);
      unsigned global_begin_index = get_page_index(base_addr);

      ADDR end_addr = trace[i].get_access_record_end(j);
      base_addr = get_page_base_addr(end_addr);
      unsigned global_end_index = get_page_index(base_addr);

      for (unsigned k = global_begin_index; k <= global_end_index; k++) {
	if (first_touch[k] == UNTOUCHED_BY_GPU)
	  first_touch[k] = i;
      }
    }
  }
}

void um_map::dump_first_touch() {
  for (unsigned i = 0; i < first_touch.size(); i++)
    printf("page %d: %d\n", i, first_touch[i]);  
}

void um_map::mark_fs_candidates(std::vector<kernel_call> &trace) { 
  calculate_first_touch(trace);
  //  dump_first_touch();
  for (unsigned i = 0; i < trace.size(); i++) {
    for (unsigned j = 0; j < trace[i].spaces(); j++) {
      int this_space = trace[i].get_access_record_space(j);
      ADDR begin_addr = trace[i].get_access_record_begin(j);
      ADDR end_addr = trace[i].get_access_record_end(j);
      ADDR base_addr;
      base_addr = get_page_base_addr(begin_addr);
      ADDR end_base_addr = get_page_base_addr(end_addr);
      unsigned global_index = get_page_index(base_addr);
      if (begin_addr && !is_aligned_begin(begin_addr)) {
	base_addr = get_page_base_addr(begin_addr);
	global_index = get_page_index(base_addr);

	/* don't add this page if it has already been marked as a candidate */
	//	if (!page_is_marked(candidates, global_index)) {
	  fs_page candidate;
	  candidate.set_gpu_begin(begin_addr - base_addr);
	  int end_offset = end_addr - base_addr;
	  
	  if (end_offset > BASE_PAGE_END_OFFSET)
	    end_offset = BASE_PAGE_END_OFFSET;
	  candidate.set_gpu_end((end_offset));
	  candidate.set_base_addr(base_addr);
	  candidate.set_index(global_index);
	  candidate.set_first_touch(first_touch[global_index]);
	  candidate.set_kernel(i);
	  int live_range_begin = i;
	  int begin_offset = begin_addr - base_addr;
	  int live_range_end = calculate_combined_post_live_range(trace, i, base_addr, begin_offset, end_offset);
	  candidate.set_post_live_range(live_range_begin, live_range_end);

	  /* if this candidate is touched in the very first kernel call */
	  /* then it does not have a pre-live-range (i.e. pre-live-range is UNDEFINED */
	  if (i > 0) {
	    live_range_end = i;
	    live_range_begin = calculate_combined_pre_live_range(trace, i, base_addr, begin_offset, end_offset);
	    candidate.set_pre_live_range(live_range_begin, live_range_end);
	  }
	  struct timestamp gpu_stamp;
	  gpu_stamp.kernel_id = trace[i].get_id();
	  gpu_stamp.kernel_instance = trace[i].get_instance();
	  candidate.add_gpu_timestamp(gpu_stamp);
	  add_candidate(candidate);
      }
      global_index = get_page_index(end_base_addr);
      if (end_addr && !is_aligned_end(end_addr, spaces[this_space].get_padding())) {
	end_base_addr = get_page_base_addr(end_addr);
	/* don't add this page, if it has already been marked as a candidate */
	//	if (!page_is_marked(candidates, global_index)) {
	  fs_page candidate;
	  int begin_offset = begin_addr - end_base_addr;
	  if (begin_offset < 0) 
	    begin_offset = 0;

	  candidate.set_gpu_begin(begin_offset);

	  candidate.set_gpu_end(end_addr - end_base_addr);
	  candidate.set_base_addr(end_base_addr);
	  candidate.set_index(global_index);
	  candidate.set_first_touch(first_touch[global_index]);
	  candidate.set_kernel(i);
	  int end_offset = end_addr - end_base_addr;
	  int live_range_begin = i;
	  int live_range_end = calculate_combined_post_live_range(trace, i, end_base_addr, begin_offset, end_offset);
	  candidate.set_post_live_range(live_range_begin, live_range_end);

	  if (i > 0) {
	    live_range_end = i;
	    live_range_begin = calculate_combined_pre_live_range(trace, i, end_base_addr, begin_offset, end_offset);
	    candidate.set_pre_live_range(live_range_begin, live_range_end);
	  }

	  struct timestamp gpu_stamp;
	  gpu_stamp.kernel_id = trace[i].get_id();
	  gpu_stamp.kernel_instance = trace[i].get_instance();
	  candidate.add_gpu_timestamp(gpu_stamp);
	  add_candidate(candidate);
      }
    }
  }
}

kernel_call::kernel_call() {}

kernel_call::kernel_call(int _id, int _instance) {
  id = _id;
  instance = _instance;
}

kernel_call::~kernel_call() {
  access_record.clear();
}


void um_map::update(unsigned id, void *begin, ADDR size) {

  ADDR begin_addr = (ADDR) begin;
  ADDR end_addr = begin_addr + size;

  end_addr = end_addr - 1;

  um_space this_space(id);
  if (id == 0)
    global_begin_addr = begin_addr;
  global_end_addr = end_addr;

  this_space.set_begin(begin_addr);
  this_space.set_end(end_addr);

  unsigned begin_page_index = get_page_index(begin_addr);
  unsigned end_page_index = get_page_index(end_addr);
  this_space.set_begin_page_index(begin_page_index);
  this_space.set_end_page_index(end_page_index);
  spaces.push_back(this_space);    

  return;
}
