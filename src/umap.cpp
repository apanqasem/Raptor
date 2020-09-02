#include<umap.h>
#include<stdio.h>
#include<iostream>

um_page::um_page() {
  gpu_begin_addr = INVALID_OFFSET;
  gpu_end_addr = INVALID_OFFSET; 
  cpu_begin_addr = INVALID_OFFSET; 
  cpu_end_addr = INVALID_OFFSET;   
  base_addr = 0;
}

um_page::um_page(unsigned long addr) {
  gpu_begin_addr = INVALID_OFFSET;
  gpu_end_addr = INVALID_OFFSET; 
  cpu_begin_addr = INVALID_OFFSET; 
  cpu_end_addr = INVALID_OFFSET;   
  base_addr = addr;
}

um_page::~um_page() {}

void um_page::dump(bool verbose) {
  if (verbose) {
    printf("base address: %p\n", (void *) base_addr);
    printf("UM index: %u\n", index);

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
      printf("%u\n", cpu_end_addr);
    else
      printf("none\n");
  }
}

bool um_page::overlap() {

  if (cpu_begin_addr > gpu_end_addr)
    return false;
  if (cpu_end_addr < gpu_begin_addr)
    return false;

  return true;
}

um_space::um_space(unsigned _id) {
  gpu_begin_addr = 0; 
  gpu_end_addr = 0; 
  cpu_begin_addr = 0; 
  cpu_end_addr = 0;   
  id = _id;
  padding = 0;
}

um_space::~um_space() {}



bool um_space::is_aligned_begin(unsigned long addr) {
  return !((addr - begin_addr) % BASE_PAGE_SIZE);
}

void um_space::dump(bool verbose) {

  if (verbose) {
    printf("[ALLOC:%d] Begin address: %p\n", id, (void *) get_begin());
    printf("[ALLOC:%d] End address: %p\n", id, (void *) get_end());
    printf("[ALLOC:%d] GPU begin access: %p\n", id, (void *) get_gpu_begin());
    printf("[ALLOC:%d] GPU end acsess: %p\n", id, (void *) get_gpu_end());
    printf("[ALLOC:%d] CPU begin access: %lu\n", id, get_cpu_begin());
    printf("[ALLOC:%d] CPU end access: %lu\n", id, get_cpu_end());
    printf("[ALLOC:%d] size: %lu bytes\n", id, get_size());
    printf("[ALLOC:%d] number of pages: %u\n", id, get_page_count());
    printf("[ALLOC:%d] begin page index: %u\n", id, get_begin_page_index());
    printf("[ALLOC:%d] end page index: %u\n", id, get_end_page_index());
    printf("[ALLOC:%d] padding: %u\n", id, get_padding());
  }
  else {
    printf("%p\n", (void *) get_begin());
    printf("%p\n", (void *) get_end());
    if (!get_gpu_begin())
      printf("0x0\n");
    else 
      printf("%p\n", (void *) get_gpu_begin());
    if (!get_gpu_end())
      printf("0x0\n");
    else 
      printf("%p\n", (void *) get_gpu_end());
    printf("%u\n", get_begin_page_index());
    printf("%u\n", get_end_page_index());
  }
}


um_map::um_map() {
  global_begin_addr = 0;
  global_end_addr = 0;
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

  if (verbose) {
    /* global properties */  
    printf("[UM] begin address: %p\n", (void *) global_begin_addr);
    printf("[UM] end address: %p\n", (void *) global_end_addr);
    printf("[UM] size: %lu bytes\n", get_global_size());
    printf("[UM] number of pages: %u\n", get_page_count());
    printf("[UM] number of spaces: %lu\n", spaces.size());
    
    if (!candidates.size())
      printf("No candidates for false sharing\n");
    else {
      for (unsigned int i = 0; i < candidates.size(); i++)
	printf("[PAGE:%d] address: %p\n", candidates[i].get_index(),
	       (void *) candidates[i].get_base_addr());
    }
    for (unsigned int i = 0; i < spaces.size(); i++)
      spaces[i].dump(true);
  }
  else {
    printf("%p\n", (void *) global_begin_addr);
    printf("%p\n", (void *) global_end_addr);

    printf("%lu\n", spaces.size());
    for (unsigned int i = 0; i < spaces.size(); i++)
      spaces[i].dump(false);
  }
}

/* is addr aligned at the beginning of a page in the UM space */
bool um_map::is_aligned_begin(unsigned long addr) {
  return !((addr - global_begin_addr) % BASE_PAGE_SIZE);
}

/* is addr aligned at the end of a page in the UM space */
bool um_map::is_aligned_end(unsigned long addr, unsigned padding) {

  if (padding == 0) {
    unsigned long end_offset = (addr - global_begin_addr) % BASE_PAGE_SIZE;
    
    if ((end_offset <= (BASE_PAGE_END_ADDRESS)) &&
	(end_offset > (BASE_PAGE_END_ADDRESS - 4)))
      return true; 
    else
      return false;
  }
  else {
    unsigned long end_offset = ((addr + padding) - global_begin_addr) % BASE_PAGE_SIZE;
    if (end_offset == BASE_PAGE_END_ADDRESS)
      return true; 
    else
      return false;
  }
}

unsigned long um_map::get_page_base_addr(unsigned long addr) {
  unsigned long norm_addr = addr - global_begin_addr;

  unsigned offset = (norm_addr % BASE_PAGE_SIZE);
  return (addr - offset);
}

unsigned um_map::get_page_index(unsigned long addr) {
  unsigned long norm_addr = addr - global_begin_addr;

  return (norm_addr / BASE_PAGE_SIZE);
}

void um_map::update_gpu_access(unsigned id, unsigned begin_offset, unsigned long extent) {

  if (id >= spaces.size()) {
    fprintf(stderr, "Invalid managed space ID\n");
    return;
  }

  unsigned long begin_addr = spaces[id].get_begin();
  unsigned long access_begin = begin_addr + begin_offset;
  unsigned long access_end = (begin_addr + begin_offset + extent) - 1;

  /* only set access if the space has not been touched before or 
     if this kernel invocation increases the range */
  if ((spaces[id].get_gpu_begin() == 0) || (access_begin < spaces[id].get_gpu_begin())) {
    spaces[id].set_gpu_begin(access_begin);
  }
  if ((spaces[id].get_gpu_end() == 0) || (access_end > spaces[id].get_gpu_end()))
    spaces[id].set_gpu_end(access_end);
}

void um_map::update_gpu_access(unsigned id) {

  if (id >= spaces.size()) {
    fprintf(stderr, "Invalid managed space ID\n");
    return;
  }

  unsigned long begin_addr = spaces[id].get_begin();
  unsigned long end_addr = spaces[id].get_end();

  /* assumes entire data structure is accessed */
  spaces[id].set_gpu_begin(begin_addr);
  spaces[id].set_gpu_end(end_addr);
}

void um_map::calculate_padding() {
  unsigned long begin_addr_prev = spaces[0].get_begin();
  unsigned long size_prev = spaces[0].get_size();
  for (unsigned int i = 1; i < spaces.size(); i++) {
    unsigned long begin_addr_next = spaces[i].get_begin();
    unsigned long offset = begin_addr_next - begin_addr_prev;
    unsigned padding = offset - size_prev;
    spaces[i - 1].set_padding(padding);
    spaces[i - 1].set_end(spaces[i - 1].get_end() + padding);
    begin_addr_prev = begin_addr_next;
    size_prev = spaces[i].get_size();
  }
}

/* TODO: merge ranges from multiple pages */
void um_map::mark_fs_candidates() {

  for (std::vector<um_space>::iterator space = spaces.begin() ; space != spaces.end(); space++) {
    unsigned long begin_addr = space->get_gpu_begin();

    if (begin_addr && !is_aligned_begin(begin_addr)) {
      unsigned long base_addr;
      base_addr = get_page_base_addr(begin_addr);
      unsigned global_index = get_page_index(base_addr);
      /* don't add this page, if it has already been marked as a candidate */
      if (!page_is_marked(candidates, global_index)) {
	um_page candidate;
	candidate.set_gpu_begin(begin_addr - base_addr);
	candidate.set_gpu_end(BASE_PAGE_END_ADDRESS);
	candidate.set_base_addr(base_addr);
	candidate.set_index(global_index);
	candidates.push_back(candidate);
      }
    }
    unsigned long end_addr = space->get_gpu_end();
    if (end_addr && !is_aligned_end(end_addr, space->get_padding())) {
      unsigned long base_addr;
      base_addr = get_page_base_addr(end_addr);
      unsigned global_index = get_page_index(base_addr);

      /* don't add this page, if it has already been marked as a candidate */
      if (!page_is_marked(candidates, global_index)) {
	um_page candidate;
	candidate.set_gpu_begin(0);
	candidate.set_gpu_end(end_addr - base_addr);
	candidate.set_base_addr(base_addr);
	candidate.set_index(global_index);
	candidates.push_back(candidate);
      }
    }
  }
}

void um_map::update(unsigned id, void *begin, unsigned long size) {

  unsigned long begin_addr = (unsigned long) begin;
  unsigned long end_addr = begin_addr + size;

  end_addr = end_addr - 1;
  //  unsigned long size = (end_addr - begin_addr) + 1;

  // printf("[ALLOC:%d] begin address: %p\n", id, begin);
  // printf("[ALLOC:%d] end address: %p\n", id, end);
  // printf("[ALLOC:%d] begin address: %lu\n", id, begin_addr);
   // printf("[ALLOC:%d] end address: %lu\n", id, end_addr);
  // printf("[ALLOC:%d] size: %lu bytes\n", id, size);
  // printf("[ALLOC:%d] number of pages: %lu\n", id, size/BASE_PAGE_SIZE);

  um_space this_space(id);
  //  unsigned last_page_offset;

  //  printf("*** updating umap: space %d\n", id);
  if (id == 0)
    global_begin_addr = begin_addr;
  global_end_addr = end_addr;

  this_space.set_begin(begin_addr);
  this_space.set_end(end_addr);
  //  this_space.set_size(size);

  unsigned begin_page_index = get_page_index(begin_addr);
  unsigned end_page_index = get_page_index(end_addr);
  this_space.set_begin_page_index(begin_page_index);
  this_space.set_end_page_index(end_page_index);
  //  this_space.set_page_count((end_page_index - begin_page_index) + 1);

  //  last_page_offset = size % BASE_PAGE_SIZE;

  // this_space.set_page_count(size / BASE_PAGE_SIZE);
  // if (spill_over_to_new_page(last_page_offset))
  //   this_space.set_page_count(this_space.get_page_count() + 1);

  // this_space.set_begin_page_index(pages.size());
  // this_space.set_end_page_index(this_space.get_begin_page_index()
  // 				+ this_space.get_page_count());

  spaces.push_back(this_space);    

#if 0
  /* adjust access for last page in umap */
  if (!last_page_filled()) {
    pages.back().set_gpu_end(BASE_PAGE_SIZE - 1);
    pages.back().set_cpu_end(BASE_PAGE_SIZE - 1);
  }

  for (unsigned int i = 0; i < this_space.get_page_count() - 1; i++) {
    um_page page;
    // page.set_gpu_begin(0);
    // page.set_gpu_end(BASE_PAGE_SIZE - 1);
    // page.set_cpu_begin(0);
    // page.set_cpu_end(BASE_PAGE_SIZE - 1);
    pages.push_back(page);
  }
  // if (spill_over_to_new_page(last_page_offset)) {
  //   um_page last_page;
  //   // last_page.set_gpu_begin(0);
  //   // last_page.set_gpu_end(last_page_offset); 
  //   // last_page.set_cpu_begin(0);
  //   // last_page.set_cpu_end(last_page_offset);
  //   pages.push_back(last_page);
  // }
  // else {
  //   um_page page;
  //   // page.set_gpu_begin(0);
  //   // page.set_gpu_end(BASE_PAGE_SIZE - 1);
  //   // page.set_cpu_begin(0);
  //   // page.set_cpu_end(BASE_PAGE_SIZE - 1);
  //   pages.push_back(page);    
  // }
#endif
}
