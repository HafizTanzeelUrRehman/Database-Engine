#pragma once

#include"Tuple.h"
#define PAGE_SIZE 4096

//contains meta data about the page
struct PageHeader{
    int page_id;
    int num_of_tuples;
    int num_of_deleted_tuples;
    int offset_pointer;
};

struct Slot{
    int offset;
    int size;
    bool is_deleted{false};
};

class Page{
    friend class DiskManager;
private:
    char data[PAGE_SIZE];


public:
    Page(int page_id = 0);


    //getter
    int get_page_id();

    //crud
    int insert_tuple(Tuple tuple);
    bool get_tuple(int slot_number, Tuple& tuple);
    bool delete_tuple(int slot_num);
    int update_tuple(int slot_num, Tuple new_tuple);

    int get_num_tuples();
    int get_total_slots();

    char* getData(){
        return this->data;
    }
};