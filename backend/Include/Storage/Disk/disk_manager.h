#pragma once

#include"Storage/Page/Page.h"
#include<unordered_map>
#include"fstream"
#define CAPACITY 100


class DiskManager{

    //file name
    string file_name;
    //page dir that maps page_id to page_offset
    unordered_map<int, size_t> pages_dir;
    //the actual file
    fstream DB_file;

    int capacity = CAPACITY;
    int next_page_id = 1;

public:

    DiskManager(const string& file_name);

    //crud operations
    void write_page(int page_id, char* data);
    void read_page(int page_id, char* data);
    void delete_page(int page_id);
    //void allocate_page(int page_id);
    size_t allocate_page();
    int allocate_new_page_id();
    bool has_page(int page_id);

    void resizeFile();

    int get_number_of_pages();
    vector<int> get_all_pages_ids();
    bool sync();
    bool reset();
    
};
