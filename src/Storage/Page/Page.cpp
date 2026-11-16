#include"Storage/Page/Page.h"

Page::Page(int page_id){
    //clear this page
    memset(data, 0, PAGE_SIZE);
    PageHeader* header = reinterpret_cast<PageHeader*>(data);
    header->page_id = page_id;
    header->num_of_tuples = 0;
    header->num_of_deleted_tuples = 0;
    header->offset_pointer = PAGE_SIZE;
}

int Page::get_page_id(){
    PageHeader* header = reinterpret_cast<PageHeader*>(this->data);
    return header->page_id;
}

int Page::insert_tuple(Tuple tuple){
    //check if there is enough space
    int tuple_size = tuple.get_tuple_size();

    PageHeader* header = reinterpret_cast<PageHeader*>(data);
    if(header == nullptr){
        throw runtime_error("header is null");
    }

    int total_slots = header->num_of_tuples + header->num_of_deleted_tuples;
    int slot_size = sizeof(Slot);
    int free_space = header->offset_pointer - (sizeof(PageHeader) + (total_slots * slot_size));

    //check for space against new tuple
    if(free_space < tuple_size + slot_size){
        return -1;
    }

    //else means there is space to insert our tuple

    //serialize the tuple first
    header->offset_pointer -= tuple_size;
    tuple.serialize_tuple(data + header->offset_pointer);
    
    //create a slot that points at this tuple
    Slot* slots = reinterpret_cast<Slot*>(data + sizeof(PageHeader));
    slots[total_slots].offset = header->offset_pointer;
    slots[total_slots].size = tuple_size;
    slots[total_slots].is_deleted = false;

    header->num_of_tuples += 1;

    return total_slots;
}


bool Page::get_tuple(int slot_number, Tuple& tuple){
    PageHeader* header = reinterpret_cast<PageHeader*>(data);
    if(header == nullptr){
        return false;
    }

    int total_slots = header->num_of_tuples + header->num_of_deleted_tuples;
    if (slot_number < 0 || slot_number >= total_slots) {
        return false;
    }

    Slot* slots = reinterpret_cast<Slot*>(data + sizeof(PageHeader));
    if (slots[slot_number].is_deleted) {
        return false;
    }

    int offset = slots[slot_number].offset;
    //load the tuple from the page
    tuple.deserialize_tuple(data + offset);

    if(tuple.get_is_deleted()){
        return false;
    }

    return true;
}

bool Page::delete_tuple(int slot_num){
    PageHeader* header = reinterpret_cast<PageHeader*>(data);
    if(header == nullptr){
        return false;
    }

    int total_slots = header->num_of_tuples + header->num_of_deleted_tuples;
    if (slot_num < 0 || slot_num >= total_slots) {
        return false;
    }

    //get tuple offset
    Slot* slots = reinterpret_cast<Slot*>(data + sizeof(PageHeader));
    if (slots[slot_num].is_deleted) {
        return false;
    }
    
    int offset = slots[slot_num].offset;

    //mark this tuple as deleted
    Tuple dummy_tupple({});
    dummy_tupple.deserialize_tuple(data + offset);
    dummy_tupple.mark_as_deleted();
    dummy_tupple.serialize_tuple(data + offset);

    //mark the slot as delete
    slots[slot_num].is_deleted = true;
    header->num_of_deleted_tuples += 1;
    header->num_of_tuples -= 1;

    return true;
}


int Page::update_tuple(int slot_num, Tuple new_tuple){
    PageHeader* header = reinterpret_cast<PageHeader*>(data);
    if(header == nullptr){
        throw runtime_error("header is null");
    }

    int total_slots = header->num_of_tuples + header->num_of_deleted_tuples;
    if (slot_num < 0 || slot_num >= total_slots) {
        return -1;
    }

    //get tuple offset
    Slot* slots = reinterpret_cast<Slot*>(data + sizeof(PageHeader));
    if (slots[slot_num].is_deleted) {
        return -1;
    }
    
    int offset = slots[slot_num].offset;
    int old_tuple_size = slots[slot_num].size;
    int new_tuple_size = new_tuple.get_tuple_size();

    if(new_tuple_size > old_tuple_size){
        this->delete_tuple(slot_num);
        int new_slot_num = this->insert_tuple(new_tuple);
        return new_slot_num;
    }

    //serialize new tuple to the page
    new_tuple.serialize_tuple(data + offset);
    slots[slot_num].size = new_tuple_size;

    return slot_num;
}

int Page::get_num_tuples() {
    PageHeader* header = reinterpret_cast<PageHeader*>(data);
    return header ? header->num_of_tuples : 0;
}

int Page::get_total_slots() {
    PageHeader* header = reinterpret_cast<PageHeader*>(data);
    return header ? (header->num_of_tuples + header->num_of_deleted_tuples) : 0;
}