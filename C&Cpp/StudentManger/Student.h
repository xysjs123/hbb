#pragma once
#include <string>

class Student
{
    public:
        std::string name;
        std::string id;
        std::string clas;
        char Role = 's';

        Student(std::string name, std::string id, std::string clas)
            : name(name), id(id), clas(clas) {}
};
