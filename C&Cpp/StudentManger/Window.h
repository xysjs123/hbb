#pragma once
#include "StudentManger.h"
#include <QtWidgets>
#include <functional>

class Window : public QMainWindow
{
    private:
        StudentManger& manager;
        Account user;
        QString pageName;
        QVBoxLayout* body = nullptr;
        QHBoxLayout* tools = nullptr;
        QTableWidget* table = nullptr;
        QLineEdit* search = nullptr;
        QLabel* count = nullptr;
        std::vector<Account> people;
        std::vector<Course> subjects;
        std::vector<Score> records;

        void showLogin();
        void showRegister(char role);
        void openPage(QString page);
        void accountPage(char role);
        void personalPage();
        void passwordPage();
        void scorePage();
        void coursePage();
        void analysisPage();
        void historyPage();
        void editAccount(Account account);
        void editCourse(Course course);
        void editScore(bool edit);
        void exportScores();
        void report();
        void refresh();
        void showCode(const QString& code);
        void showCodes(char role, const QList<qint64>& numbers, bool imported = false);
        void saveCodes(char role, const QList<qint64>& numbers);
        void makeTable(const QStringList& headers, const QString& hint);
        void addRow(const QStringList& cells);
        void filter();
        int selected();
        void batchDelete(StudentManger::RecordType type);
        bool confirmStudentDeletion(const QList<qint64>& numbers);
        bool confirm(const QString& message);
        QPushButton* button(const QString& text, std::function<void()> action,
                            const QString& style = "normal");
        QLineEdit* input(const QString& hint, bool secret = false);
        QLabel* label(const QString& text, const QString& style = "normal");
        void submit(QDialog& box, QVBoxLayout* layout, std::function<void()> action,
                    const QString& text = "保存");

    public:
        explicit Window(StudentManger& manager);
};
