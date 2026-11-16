#pragma once


#include"Field.h"
#include<vector>

using namespace std;

class Tuple{
private:
    //tuple is just a vector of fields
    vector<Field> fields;

    //meta data
    bool is_deleted{false};
    int size{0};
public:
    //constructor
    Tuple(vector<Field> fields);

    //getters:
    bool get_is_deleted();
    int get_tuple_size();
    vector<Field> get_tuple_fields();
    Field get_field(int index);

    void print_tuple();

    void mark_as_deleted();

    void serialize_tuple(char* buffer);
    void  deserialize_tuple(char* buffer);
};