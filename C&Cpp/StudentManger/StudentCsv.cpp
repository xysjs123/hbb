#include "StudentManger.h"
#include <QFile>
#include <QSaveFile>
#include <QTextStream>
#include <QSet>

namespace
{
    // 每份档案占一行，带逗号的字段用双引号包围，内部双引号写两次。
    QStringList parseRow(const QString& text)
    {
        QStringList fields;
        int pos = 0;
        while (true)
        {
            QString value;
            if (pos < text.size() && text[pos] == '"')
            {
                ++pos;
                while (true)
                {
                    if (pos >= text.size()) throw QString("字段引号未闭合。");
                    QChar ch = text[pos++];
                    if (ch == '"')
                    {
                        if (pos >= text.size() || text[pos] != '"') break;
                        ++pos;
                    }
                    value += ch;
                }
            }
            else
            {
                while (pos < text.size() && text[pos] != ',')
                {
                    if (text[pos] == '"') throw QString("字段引号位置有误。");
                    value += text[pos++];
                }
            }
            fields << value.trimmed();
            if (pos == text.size()) break;
            if (text[pos++] != ',') throw QString("引号后缺少英文逗号。");
        }
        return fields;
    }

    QString quote(QString field)
    {
        if (!field.isEmpty() && QString("=+-@").contains(field.front()))
            field.prepend('\'');
        return "\"" + field.replace("\"","\"\"") + "\"";
    }
}

QList<QStringList> StudentManger::importStudents(const QString& file)
{
    check("ta");
    QFile input(file);
    if (!input.open(QIODevice::ReadOnly | QIODevice::Text)) throw input.errorString();
    QTextStream in(&input);
    if (parseRow(in.readLine().trimmed()) != QStringList{"学号","姓名","班级"})
        throw QString("请使用 UTF-8 CSV，首行为：学号,姓名,班级");
    int line = 1;
    QList<QStringList> codes;
    run("BEGIN IMMEDIATE");
    try
    {
        while (!in.atEnd())
        {
            ++line;
            auto text = in.readLine().trimmed();
            if (text.isEmpty()) continue;
            if (text.contains(QChar::ReplacementCharacter)) throw QString("请检查 UTF-8 编码。");
            auto fields = parseRow(text);
            if (fields.size()!=3) throw QString("应有学号、姓名和班级三列。");
            auto code = addStudent({fields[1].toStdString(),fields[0].toStdString(),fields[2].toStdString()});
            codes.append({fields[0],fields[1],code});
        }
        if (input.error()!=QFileDevice::NoError || codes.isEmpty()) throw QString("文件读取失败或没有数据。");
        logEvent("导入学生",QString("CSV · 新增 %1 人").arg(codes.size()));
        run("COMMIT");
        return codes;
    }
    catch (const QString& error)
    {
        db.rollback();
        throw QString("第 %1 行：%2\n本次导入已全部撤销。").arg(line).arg(error);
    }
    catch (...)
    {
        db.rollback();
        throw;
    }
}

void StudentManger::exportStudents(const QString& file, const QList<qint64>& numbers)
{
    auto students = accounts('s');
    QSet<qint64> selected(numbers.begin(),numbers.end());
    QSaveFile output(file);
    if (!output.open(QIODevice::WriteOnly)) throw output.errorString();
    QTextStream out(&output);
    out.setGenerateByteOrderMark(true);
    out << "学号,姓名,班级\n";
    int count = 0;
    for (const auto& a : students)
    {
        if (!selected.contains(a.number)) continue;
        out << a.id << "," << quote(a.name) << "," << quote(a.clas) << "\n";
        ++count;
    }
    if (!count || count!=selected.size()) throw QString("学生记录已变化，请刷新后重试。");
    out.flush();
    if (out.status()!=QTextStream::Ok || !output.commit()) throw QString("无法保存 CSV。");
    logEvent("导出学生",QString("CSV · %1 人").arg(count));
}

int StudentManger::exportCodes(const QString& file, char role, const QList<qint64>& numbers)
{
    const auto entries = pendingCodes(role,numbers);
    if (entries.isEmpty()) throw QString("没有可导出的待激活账号。");
    QSaveFile output(file);
    if (!output.open(QIODevice::WriteOnly)) throw output.errorString();
    QTextStream out(&output);
    out.setGenerateByteOrderMark(true);
    out << (role=='s' ? "学号,姓名,班级,激活码\n" : "工号,姓名,激活码\n");
    int count = 0;
    for (const auto& item : entries)
    {
        if (item.code.isEmpty()) continue;
        out << item.account.id << "," << quote(item.account.name) << ",";
        if (role=='s') out << quote(item.account.clas) << ",";
        out << item.code << "\n";
        ++count;
    }
    if (!count) throw QString("此范围内没有能读取的激活码。请先在“查看激活码”中补发。");
    out.flush();
    if (out.status()!=QTextStream::Ok || !output.commit()) throw QString("无法保存激活码文件。");
    logEvent("导出激活码",QString("%1 · %2 人").arg(role=='s' ? "学生" : "老师").arg(count));
    return count;
}
