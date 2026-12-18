#pragma once
#include "Account.h"
#include "Score.h"
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QVariant>
#include <vector>

class StudentManger
{
    private:
        QSqlDatabase db;
        qint64 current = 0;
        int version = 0;

        QSqlQuery run(const QString& sql, const QVariantList& values = {});
        Account readAccount(const QSqlQuery& row);
        Account check(const QByteArray& roles);
        Account target(qint64 number);
        void checkId(char role, const QString& id, qint64 except = 0);
        void checkPassword(const QString& password);
        void checkScore(double score);
        void requireChange(const QSqlQuery& query);

    public:
        explicit StudentManger(const QString& file);
        ~StudentManger();
        Q_DISABLE_COPY(StudentManger)

        Account login(char role, QString id, const QString& password);
        void logout();
        Account personal();
        void registerAccount(char role, QString id, QString code, const QString& password);
        void changeAccount(const QString& oldPassword, const QString& password, QString id);

        std::vector<Account> accounts(char role);
        QString addStudent(const Student& s);
        QString addTeacher(const Teacher& t);
        QString saveAccount(Account a);
        QString resetPassword(qint64 number);
        void setEnabled(qint64 number, bool enabled);
        void deleteAccount(qint64 number);

        std::vector<Course> courses();
        QList<QPair<qint64, QString>> teachers();
        void saveCourse(Course c);
        void deleteCourse(qint64 number);
        std::vector<Score> scores(qint64 course = 0);
        void saveScore(qint64 student, qint64 course, double score, bool edit);
        void deleteScore(qint64 student, qint64 course);

        int importScores(const QString& file);
};
