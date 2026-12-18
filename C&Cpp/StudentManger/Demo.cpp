#include "StudentManger.h"

// 只供 --demo 创建的临时库使用。所有人名和成绩均为演示数据。
void prepareDemo(StudentManger& manager)
{
    manager.login('a',"admin","Admin@123456");
    QString code = manager.addTeacher({"陈老师","T001"});
    manager.registerAccount('t',"T001",code,"Demo@123");
    QStringList names = {"林晓","陈思远","周然","李可","张玉","叶晨","任云","余星"};
    for (int i=0; i<names.size(); ++i)
    {
        QString id = QString("S00%1").arg(i+1);
        code = manager.addStudent({names[i].toStdString(), id.toStdString(), i<4 ? "软件一班" : "软件二班"});
        if (i==0) manager.registerAccount('s',id,code,"Demo@123");
    }
    manager.login('t',"T001","Demo@123");
    manager.saveCourse({0,"M001","高等数学",0,{}});
    manager.saveCourse({0,"M002","大学英语",0,{}});
    manager.saveCourse({0,"M003","程序设计",0,{}});
    auto courses = manager.courses();
    auto students = manager.accounts('s');
    const double scores[8][3] = {
        {89.5,85,95}, {92,90,98}, {85,83,86}, {78,66,95},
        {71,88,79}, {64,95,85}, {57,71,82}, {50,68,91}
    };
    for (int i=0; i<8; ++i)
        for (int j=0; j<3; ++j)
            manager.saveScore(students[i].number,courses[j].number,scores[i][j],false);
    manager.saveScore(students.front().number,courses.front().number,92,true);
    manager.logout();
}
