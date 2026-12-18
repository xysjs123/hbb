#pragma once
#include <QString>

class Course
{
    public:
        qint64 number = 0;
        QString id, name;
        qint64 teacher = 0;
        QString teacherName;
};

class Score
{
    public:
        qint64 student = 0, course = 0;
        QString id, name, clas, courseId, subject;
        double score = 0;

        QString level() const
        {
            if (score >= 90) return "优秀";
            if (score >= 80) return "良好";
            if (score >= 70) return "中等";
            if (score >= 60) return "及格";
            return "不及格";
        }
};
