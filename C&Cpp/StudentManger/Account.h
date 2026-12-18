#pragma once
#include "Student.h"
#include "Teacher.h"
#include <QString>

// number 是数据库内部编号，id 是允许修改的学号、工号或管理员账号。
class Account
{
    public:
        qint64 number = 0;
        QString name, id, clas;
        char Role = 0;
        bool active = false;
        bool enabled = true;
};

class Student_Account
{
    public:
        Student s;
        explicit Student_Account(const Account& a)
            : s(a.name.toStdString(), a.id.toStdString(), a.clas.toStdString()) {}
};

class Teacher_Account
{
    public:
        Teacher t;
        explicit Teacher_Account(const Account& a)
            : t(a.name.toStdString(), a.id.toStdString()) {}
};
