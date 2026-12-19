#include"Storage/Page/Field.h"



Field::Field(FieldType type, int value){
    this->field_type = FieldType(type);
    this->VALUE_INT = value;
    this->size = sizeof(value);
    this->is_null = false;
}

Field::Field(FieldType type, double value){
    this->field_type = FieldType(type);
    this->VALUE_DOUBLE = value;
    this->size = sizeof(value);
    this->is_null = false;
}

Field::Field(FieldType type, bool value){
    this->field_type = FieldType(type);
    this->VALUE_BOOL = value;
    this->size = sizeof(value);
    this->is_null = false;
}

Field::Field(FieldType type, const char* value){
    this->field_type = FieldType(type);
    this->size = strlen(value) + 1;
    this->string_storage = std::shared_ptr<char[]>(new char[this->size]);
    this->VALUE_STRING = this->string_storage.get();
    strcpy(const_cast<char*>(this->VALUE_STRING), value);
    this->is_null = false;
}


Field::Field(FieldType type){
    this->field_type = type;
    this->is_null = true;

    switch (type) {
        case FieldType::TYPE_INT: VALUE_INT = 0; size = sizeof(int); break;
        case FieldType::TYPE_DOUBLE: VALUE_DOUBLE = 0; size = sizeof(double); break;
        case FieldType::TYPE_BOOL: VALUE_BOOL = false; size = sizeof(bool); break;
        case FieldType::TYPE_STRING: VALUE_STRING = ""; size = 1; break;
    }
}

string get_type_as_string(FieldType type){
    switch(type){
        case FieldType::TYPE_INT:
            return "TYPE_INT";
        case FieldType::TYPE_DOUBLE:
            return "TYPE_DOUBLE";
        case FieldType::TYPE_BOOL:
            return "TYPE_BOOL";
        case FieldType::TYPE_STRING:
            return "TYPE_STRING";
        default:
            return "NULL";
    }
}

FieldType Field::get_field_type(){
    //convert the type into a string
    return this->field_type;
}


int Field::get_field_size(){
    return this->size;
}


bool Field::get_is_null(){
    return this->is_null;
}


int Field::get_value_int(){
    return this->VALUE_INT;
}


double Field::get_value_double(){
    return this->VALUE_DOUBLE;
}


bool Field::get_value_bool(){
    return this->VALUE_BOOL;
}


string Field::get_value_string(){
    return string(this->VALUE_STRING);
}

void Field::print_field(){
    cout << "Field Type : " << get_type_as_string(this->field_type) << endl;
    cout << "Field Size : " << this->size << endl;
    cout << "Field is null : " << this->is_null << endl;

    switch(this->field_type){
        case FieldType::TYPE_INT:
            cout << left << setw(15) << this->VALUE_INT << endl;
            break;
        case FieldType::TYPE_DOUBLE:
            cout << left << setw(15) << this->VALUE_DOUBLE << endl;
            break;
        case FieldType::TYPE_BOOL:
            cout << left << setw(15) << this->VALUE_BOOL << endl;
            break;
        case FieldType::TYPE_STRING:
            cout << left << setw(15) << this->VALUE_STRING << endl;
            break;
        default:
            cout << "Field Value : NULL" << endl;
    }
}

// [type,is_null,size,value]
void Field::serialize_field(char* buffer){
    int offset{1};

    //serialize is null
    memcpy(buffer + offset, &this->is_null, sizeof(this->is_null));
    offset += sizeof(this->is_null);

    //serialize size
    memcpy(buffer + offset, &this->size, sizeof(this->size));
    offset += sizeof(this->size);

    //serialize value based on type
    switch(this->field_type){
        case FieldType::TYPE_INT:
            buffer[0] = 'I';
            memcpy(buffer + offset, &this->VALUE_INT, sizeof(this->VALUE_INT));
            offset += sizeof(this->VALUE_INT);
            break;
        case FieldType::TYPE_DOUBLE:
            buffer[0] = 'D';
            memcpy(buffer + offset, &this->VALUE_DOUBLE, sizeof(this->VALUE_DOUBLE));
            offset += sizeof(this->VALUE_DOUBLE);
            break;
        case FieldType::TYPE_BOOL:
            buffer[0] = 'B';
            memcpy(buffer + offset, &this->VALUE_BOOL, sizeof(this->VALUE_BOOL));
            offset += sizeof(this->VALUE_BOOL);
            break;
        case FieldType::TYPE_STRING:
            buffer[0] = 'S';
            memcpy(buffer + offset, this->VALUE_STRING, this->size);
            offset += size;
            break;
        default:
            break;
    }
}

void Field::deserialize_field(char* buffer){
    string_storage.reset();
    char type = buffer[0];
    int offset{1};

    //deserialize is null
    memcpy(&this->is_null, buffer + offset, sizeof(this->is_null));
    offset += sizeof(this->is_null);

    //deserialize size
    memcpy(&this->size, buffer + offset, sizeof(this->size));
    offset += sizeof(this->size);

    //load the values
    //['I', 'B', 'D', 'S']
    //deserialize value based on type
    switch(buffer[0]){
        case 'I':
            this->field_type = FieldType::TYPE_INT;
            memcpy(&this->VALUE_INT, buffer + offset, sizeof(this->VALUE_INT));
            offset += sizeof(this->VALUE_INT);
            break;
        case 'D':
            this->field_type = FieldType::TYPE_DOUBLE;
            memcpy(&this->VALUE_DOUBLE, buffer + offset, sizeof(this->VALUE_DOUBLE));
            offset += sizeof(this->VALUE_DOUBLE);
            break;
        case 'B':
            this->field_type = FieldType::TYPE_BOOL;
            memcpy(&this->VALUE_BOOL, buffer + offset, sizeof(this->VALUE_BOOL));
            offset += sizeof(this->VALUE_BOOL);
            break;
        case 'S':
            this->field_type = FieldType::TYPE_STRING;
            string_storage = std::shared_ptr<char[]>(new char[this->size + 1]);
            VALUE_STRING = string_storage.get();
            memcpy((void*)VALUE_STRING, buffer + offset, size);
            ((char*)VALUE_STRING)[size] = '\0';
            offset += size;
            break;
        default:
            break;
    }
}

int Field::get_serialized_size(){
    int res_size = 1 + sizeof(is_null) + sizeof(size) + size;
    return res_size;
}
