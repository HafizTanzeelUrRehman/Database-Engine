#include"Storage/Page/Tuple.h"

Tuple::Tuple(vector<Field> fields){
    this->is_deleted = false;
    this->size = sizeof(bool) + sizeof(int) + sizeof(int); // is_deleted + size + num_fields
    for(auto& f : fields){
        this->fields.push_back(f);
        this->size += f.get_serialized_size();
    }
}

bool Tuple::get_is_deleted(){
    return this->is_deleted;
}

int Tuple::get_tuple_size(){
    return this->size;
}

vector<Field> Tuple::get_tuple_fields(){
    return this->fields;
}

void Tuple::print_tuple(){
    cout << "Tuple Size : " << this->size << endl;
    cout << "Tuple is deleted : " << this->is_deleted << endl;

    for(auto& f : this->fields){
        f.print_field();
    }
}

void Tuple::mark_as_deleted(){
    this->is_deleted = true;
}

void Tuple::serialize_tuple(char* buffer){
    int offset{0};

    //serialize is deleted
    memcpy(buffer + offset, &this->is_deleted, sizeof(this->is_deleted));
    offset += sizeof(this->is_deleted);

    //serialize size
    memcpy(buffer + offset, &this->size, sizeof(this->size));
    offset += sizeof(this->size);

    //serialize number of fields
    int num_fields = (int)this->fields.size();
    memcpy(buffer + offset, &num_fields, sizeof(num_fields));
    offset += sizeof(num_fields);

    //serialize fields
    for(auto& f : fields){
        f.serialize_field(buffer + offset);
        offset += f.get_serialized_size();
    }
}

void Tuple::deserialize_tuple(char* buffer){
    int offset{0};

    //deserialize is deleted
    memcpy(&this->is_deleted, buffer + offset, sizeof(this->is_deleted));
    offset += sizeof(this->is_deleted);

    //deserialize size
    memcpy(&this->size, buffer + offset, sizeof(this->size));
    offset += sizeof(this->size);

    int num_fields = 0;
    memcpy(&num_fields, buffer + offset, sizeof(num_fields));
    offset += sizeof(num_fields);

    this->fields.clear();

    //deserialize fields
    for(int i = 0; i < num_fields; i++){
        Field f(FieldType::TYPE_INT);
        f.deserialize_field(buffer + offset);
        offset += f.get_serialized_size();
        this->fields.push_back(f);
    }
}

Field Tuple::get_field(int index){ return this->fields[index]; }