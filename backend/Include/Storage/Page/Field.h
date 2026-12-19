#pragma once

#include<iostream>
#include<cstring>
#include<cassert>
#include"iomanip"
#include<memory>

using namespace std;


enum class FieldType{TYPE_INT, TYPE_DOUBLE, TYPE_BOOL, TYPE_STRING};

class Field{
    private:
    // field type : int, double, string, bool
    FieldType field_type;
    //field value:
    union{
        int VALUE_INT;
        bool VALUE_BOOL;
        double VALUE_DOUBLE;
        const char* VALUE_STRING;
    };
    // Copies share ownership of string bytes read from pages.
    std::shared_ptr<char[]> string_storage;

    //meta data
    bool is_null;

    //size of field
    int size;

public:
//constructor:
    Field(FieldType type, int value);
    Field(FieldType type, double value);
    Field(FieldType type, bool value);
    Field(FieldType type, const char* value);

    Field(FieldType type);

    //getters:
    FieldType get_field_type();
    int get_field_size();
    bool get_is_null();

    int get_value_int();
    double get_value_double();
    bool get_value_bool();
    string get_value_string();

    void print_field();
    void serialize_field(char* buffer);
    void deserialize_field(char* buffer);
    int get_serialized_size();

};
