#pragma once
#include <string>

class Teacher
{
    public:
        std::string name;
        std::string id;
        char Role = 't';

        Teacher(std::string name, std::string id) : name(name), id(id) {}
};
