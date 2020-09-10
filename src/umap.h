#include<vector>

const unsigned BASE_PAGE_SIZE = 4 * 1024;
const unsigned BASE_PAGE_END_ADDRESS = BASE_PAGE_SIZE - 1;
const unsigned INVALID_OFFSET = BASE_PAGE_SIZE;
const unsigned SIZEOF_DATA_TYPE = 4;

class um_page {
 public:
  um_page();
  um_page(unsigned long addr);
  ~um_page();

  unsigned get_gpu_begin() { return gpu_begin_addr; }
  unsigned get_gpu_end() { return gpu_end_addr; }
  unsigned get_cpu_begin() { return cpu_begin_addr; }
  unsigned get_cpu_end() { return cpu_end_addr; }

  unsigned long get_base_addr() { return base_addr; }
  unsigned get_index() { return index; }
  
  void set_gpu_begin(unsigned long addr) { gpu_begin_addr = addr; }
  void set_gpu_end(unsigned long addr) { gpu_end_addr = addr; }
  void set_cpu_begin(unsigned long addr) { cpu_begin_addr = addr - base_addr; }
  void set_cpu_end(unsigned long addr) { cpu_end_addr = addr - base_addr; }

  void set_base_addr(unsigned long addr) { base_addr = addr; }
  void set_index(unsigned _index) { index = _index; }

  bool overlap();

  void dump(bool verbose);
  
private:
  unsigned gpu_begin_addr; 
  unsigned gpu_end_addr; 
  unsigned cpu_begin_addr; 
  unsigned cpu_end_addr; 
  
  unsigned long base_addr;
  unsigned index;                // global index within UM space 
};



class um_space {
 public:
  um_space(unsigned);
  ~um_space();
  unsigned long get_begin() { return begin_addr; }
  unsigned long get_end() { return end_addr; }
  unsigned long get_gpu_begin() { return gpu_begin_addr; }
  unsigned long get_gpu_end() { return gpu_end_addr; }
  unsigned long get_cpu_begin() { return cpu_begin_addr; }
  unsigned long get_cpu_end() { return cpu_end_addr; }
  unsigned long get_size() { return ((end_addr - begin_addr) + 1);}
  unsigned get_page_count() { return ((end_page_index - begin_page_index) + 1); }
  unsigned get_padding() { return padding; }

  unsigned get_begin_page_index() { return begin_page_index;}
  unsigned get_end_page_index() { return end_page_index; }

  void set_begin(unsigned long addr) { begin_addr = addr; }
  void set_end(unsigned long addr) { end_addr = addr; }
  void set_gpu_begin(unsigned long addr) { gpu_begin_addr = addr; }
  void set_gpu_end(unsigned long addr) { gpu_end_addr = addr; }
  void set_cpu_begin(unsigned long addr) { cpu_begin_addr = addr; }
  void set_cpu_end(unsigned long addr) { cpu_end_addr = addr; }

  void set_padding(unsigned _padding) { padding = _padding; }
  void set_begin_page_index(unsigned index) { begin_page_index = index; }
  void set_end_page_index(unsigned index) { end_page_index = index; }

  bool is_aligned_begin(unsigned long addr);
  bool is_aligned_end(unsigned long addr);

  void dump(bool verbose);

 private:
  unsigned id;

  unsigned long begin_addr;
  unsigned long end_addr;

  unsigned begin_page_index;
  unsigned end_page_index;

  unsigned long gpu_begin_addr; 
  unsigned long gpu_end_addr; 
  unsigned long cpu_begin_addr; 
  unsigned long cpu_end_addr; 

  unsigned padding;
};

class um_map {
 public:
  um_map();
  ~um_map();
  unsigned get_page_count() { return (get_page_index(global_end_addr) + 1); }
  unsigned get_space_count() { return spaces.size(); }
  unsigned long get_global_size() { return ((global_end_addr - global_begin_addr) + 1);}
  unsigned get_global_page_offset();

  std::vector<um_page> get_candidates() { return candidates; }

  bool page_is_marked(std::vector<um_page> &pages, unsigned page_index);
  bool last_page_filled();
  bool spill_over_to_new_page(unsigned offset);

  void update(unsigned, void *, unsigned long);
  void update_gpu_access(unsigned id); 
  void update_gpu_access(unsigned id, unsigned begin_offset, unsigned long extent); 
  void dump(bool verbose);
  bool is_aligned_begin(unsigned long addr);
  bool is_aligned_end(unsigned long addr, unsigned padding);

  unsigned long get_page_base_addr(unsigned long addr);
  unsigned get_page_index(unsigned long addr);

  void set_global_begin(unsigned long addr) { global_begin_addr = addr; }
  void set_global_end(unsigned long addr) { global_end_addr = addr; }

  void add_space(um_space& space) { spaces.push_back(space); }

  void mark_fs_candidates();
  void calculate_padding();

  
 private:
  std::vector<um_page> pages; 
  std::vector<um_space> spaces; 
  unsigned long global_begin_addr;
  unsigned long global_end_addr;

  // list of pages in this space that are false sharing candidates
  // for dense access at most two candidate pages in a given space
  // for sparse access there could be many 
  std::vector<um_page> candidates; 
  

};


/*** EXTERN DECLARATION FOR INSTRUMENTED SRC ***/ 
extern um_map map;

