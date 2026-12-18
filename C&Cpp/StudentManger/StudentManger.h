#pragma once
#include "Account.h"
#include "Score.h"
#include "Statistics.h"
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QVariant>
#include <vector>

struct Activation
{
    Account account;
    QString code;
};

struct StudentRemoval
{
    qint64 number;
    QString id, name, clas;
    int scoreCount;
};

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
        void setupAudit();
        void logEvent(const QString& action, const QString& detail);
        QList<Activation> pendingCodes(char role, const QList<qint64>& numbers);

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
        QList<Activation> activationCodes(char role, const QList<qint64>& numbers);
        int exportCodes(const QString& file, char role, const QList<qint64>& numbers);
        int reissueMissing(char role, const QList<qint64>& numbers);
        void setEnabled(qint64 number, bool enabled);
        void deleteAccount(qint64 number);
        QList<StudentRemoval> previewStudentDeletion(const QList<qint64>& numbers);
        void deleteStudents(const QList<StudentRemoval>& confirmed);

        std::vector<Course> courses();
        QList<QPair<qint64, QString>> teachers();
        void saveCourse(Course c);
        void deleteCourse(qint64 number);
        std::vector<Score> scores(qint64 course = 0);
        void saveScore(qint64 student, qint64 course, double score, bool edit);
        void deleteScore(qint64 student, qint64 course);
        enum class RecordType { Student, Teacher, Course, Score };
        void deleteBatch(RecordType type, const QList<QPair<qint64,qint64>>& keys);

        int importScores(const QString& file);
        QList<QStringList> importStudents(const QString& file);
        void exportStudents(const QString& file, const QList<qint64>& numbers);
        Statistics statistics(const QString& clas, qint64 course, bool byAverage);
        QList<QStringList> history(const QString& keyword, int days);
        void logExport(bool pdf, int count);
};
