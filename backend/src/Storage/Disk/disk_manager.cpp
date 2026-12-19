#ifdef _WIN32
#ifndef _HAS_STD_BYTE
#define _HAS_STD_BYTE 0
#endif
#endif

#include"Storage/Disk/disk_manager.h"
#include<filesystem>
#include<algorithm>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif


DiskManager::DiskManager(const string& file_name){
    this->file_name = file_name;
    //open the file in read and write mode
    this->DB_file.open(file_name, ios::in | ios::out | ios::binary);
    if(!this->DB_file.is_open()){
        //if file does not exist then create it
        this->DB_file.open(file_name, ios::in | ios::trunc | ios::out | ios::binary);
        

        //then resize the file
        int new_size = capacity * PAGE_SIZE;
        filesystem::resize_file(file_name, new_size);

        cout << "File created and resized to " << new_size << " bytes" << endl;
    }else {
        cout << "File opened successfully" << endl;
        capacity = static_cast<int>(std::filesystem::file_size(file_name) / PAGE_SIZE);
        // Page zero is reserved. Allocated pages are written sequentially.
        for (int slot = 1; slot < capacity; ++slot) {
            PageHeader header{};
            DB_file.seekg(static_cast<std::streamoff>(slot) * PAGE_SIZE);
            DB_file.read(reinterpret_cast<char*>(&header), sizeof(header));
            if (!DB_file || header.page_id == 0) break;
            if (header.page_id > 0) {
                pages_dir[header.page_id] = static_cast<size_t>(slot) * PAGE_SIZE;
                next_page_id = std::max(next_page_id, header.page_id + 1);
            }
            next_page_id = std::max(next_page_id, slot + 1);
        }
        DB_file.clear();
    }

}



void DiskManager::write_page(int page_id, char* data){
    
    size_t offset = 0;
    //check if page_id is in pages_dir
    if(this->pages_dir.find(page_id) != pages_dir.end()){
        //if page_id is in pages_dir then get the offset
        offset = pages_dir[page_id];
    }else{
        //if page_id is not in pages_dir 
        //allocate new one

        offset = allocate_page();
    }

    //seek to the offset
    DB_file.seekp(offset);

    //write the data to the file
    DB_file.write(data, PAGE_SIZE);

    //then update our page dir
    this->pages_dir[page_id] = offset;

    //flush to the disk
    DB_file.flush();

    // pages_dir[page_id] = offset;

    // delete new_page;

    // return offset;
}


void DiskManager::read_page(int page_id, char* data){
    //check the pages dir
    if(this->pages_dir.find(page_id) == pages_dir.end()){
        cout<< "This page is not found"<<endl;
        return;
    }

    //if found
    size_t offset = pages_dir[page_id];
    DB_file.seekg(offset, ios::beg);
    DB_file.read(data, PAGE_SIZE);

    if(DB_file.fail()){
        throw runtime_error("failed to read the data");
    }
}



void DiskManager::delete_page(int page_id){
    pages_dir.erase(page_id);
}



void DiskManager::resizeFile(){
    //increase the capacity
    this->capacity *= 2;
    int new_size = this->capacity * PAGE_SIZE;
    filesystem::resize_file(file_name, new_size);
}


size_t DiskManager::allocate_page(){
    if(next_page_id >= capacity){
        resizeFile();
    }
    return static_cast<size_t>(next_page_id++) * PAGE_SIZE;
}

bool DiskManager::has_page(int page_id){
    return this->pages_dir.find(page_id) != this->pages_dir.end();
}

int DiskManager::allocate_new_page_id(){
    if(next_page_id >= capacity){
        resizeFile();
    }
    int page_id = next_page_id++;
    size_t offset = (size_t)page_id * PAGE_SIZE;

    Page new_page(page_id);
    DB_file.seekp(offset);
    DB_file.write(new_page.getData(), PAGE_SIZE);
    DB_file.flush();

    this->pages_dir[page_id] = offset;
    return page_id;
}

int DiskManager::get_number_of_pages(){
    return this->pages_dir.size();
}


vector<int> DiskManager::get_all_pages_ids(){
    vector<int> res;
    for(auto& [page_id, offset]:this->pages_dir){
        res.push_back(page_id);
    }

    return res;
}

bool DiskManager::sync() {
    DB_file.flush();
    if (!DB_file.good()) return false;
#ifdef _WIN32
    int file = _open(file_name.c_str(), _O_RDWR | _O_BINARY);
    if (file < 0) return false;
    bool ok = _commit(file) == 0;
    _close(file);
    return ok;
#else
    int file = open(file_name.c_str(), O_RDWR);
    if (file < 0) return false;
    bool ok = fsync(file) == 0;
    close(file);
    return ok;
#endif
}

bool DiskManager::reset() {
    DB_file.close();
    pages_dir.clear();
    next_page_id = 1;
    std::ofstream fresh(file_name, std::ios::binary | std::ios::trunc);
    if (!fresh) return false;
    fresh.close();
    std::filesystem::resize_file(file_name, static_cast<uintmax_t>(capacity) * PAGE_SIZE);
    DB_file.open(file_name, ios::in | ios::out | ios::binary);
    return DB_file.is_open();
}
