#include "StudentManger.h"
#include <QFile>
#include <QRegularExpression>
#include <QSqlError>
#include <QUuid>
#include <cmath>
#include <windows.h>
#include <bcrypt.h>

using namespace std;

namespace
{
    void require(bool ok, const QString& message)
    {
        if (!ok) throw message;
    }

    QByteArray randomBytes(int size)
    {
        QByteArray data(size, 0);
        auto bytes = reinterpret_cast<PUCHAR>(data.data());
        require(BCryptGenRandom(nullptr, bytes, size, BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0,
                "生成随机数失败。");
        return data;
    }

    // 每个密码独立加盐，存储 16 字节盐和 32 字节派生值。
    QByteArray hashPassword(const QString& password, QByteArray salt = {})
    {
        if (salt.isEmpty()) salt = randomBytes(16);
        QByteArray data = password.toUtf8(), hash(32, 0);
        BCRYPT_ALG_HANDLE handle = nullptr;
        require(BCryptOpenAlgorithmProvider(&handle, BCRYPT_SHA256_ALGORITHM, nullptr,
                BCRYPT_ALG_HANDLE_HMAC_FLAG) == 0, "无法打开密码算法。");
        NTSTATUS status = BCryptDeriveKeyPBKDF2(handle,
            reinterpret_cast<PUCHAR>(data.data()), data.size(),
            reinterpret_cast<PUCHAR>(salt.data()), salt.size(), 600000,
            reinterpret_cast<PUCHAR>(hash.data()), hash.size(), 0);
        BCryptCloseAlgorithmProvider(handle, 0);
        require(status == 0, "密码处理失败。");
        return salt + hash;
    }

    bool matches(const QString& password, const QByteArray& stored)
    {
        return stored.size() == 48 && hashPassword(password, stored.left(16)) == stored;
    }

    QString roleText(char role)
    {
        return QString(QChar::fromLatin1(role));
    }

    void validText(const QString& value, const QString& label)
    {
        static const QRegularExpression bad("[\\x00-\\x1F\\x7F]");
        require(!value.isEmpty() && value.size() <= 64 && !value.contains(bad),
                label + "应为 1～64 个字符，不能含换行或制表符。");
    }

    void validId(const QString& id)
    {
        static const QRegularExpression format("^[a-zA-Z0-9_][a-zA-Z0-9_.-]{0,31}$");
        require(format.match(id).hasMatch(), "编号需为 1～32 位字母、数字或下划线，中间可含点和短横线。");
    }
}

QSqlQuery StudentManger::run(const QString& sql, const QVariantList& values)
{
    QSqlQuery query(db);
    if (!query.prepare(sql)) throw query.lastError().text();
    for (const auto& value : values) query.addBindValue(value);
    if (!query.exec())
    {
        if (query.lastError().text().contains("FOREIGN KEY"))
            throw QString("仍有关联的成绩或课程，请先处理关联记录。");
        if (query.lastError().text().contains("UNIQUE"))
            throw QString("这条记录已存在，请检查编号或修改已有记录。");
        throw query.lastError().text();
    }
    return query;
}

void StudentManger::requireChange(const QSqlQuery& query)
{
    require(query.numRowsAffected() == 1, "记录已变化或不存在，请刷新后再试。");
}

StudentManger::StudentManger(const QString& file)
{
    db = QSqlDatabase::addDatabase("QSQLITE", QUuid::createUuid().toString());
    db.setDatabaseName(file);
    require(db.open(), "打开数据库失败：" + db.lastError().text());
    run("PRAGMA foreign_keys = ON");
    run("PRAGMA busy_timeout = 3000");
    run("BEGIN IMMEDIATE");
    try
    {
        run(R"(CREATE TABLE IF NOT EXISTS account(
            number INTEGER PRIMARY KEY AUTOINCREMENT,
            role TEXT NOT NULL CHECK(role IN ('a','t','s')),
            id TEXT NOT NULL, name TEXT NOT NULL, clas TEXT NOT NULL DEFAULT '',
            password BLOB, activation BLOB, enabled INTEGER NOT NULL DEFAULT 1,
            version INTEGER NOT NULL DEFAULT 1, UNIQUE(role,id),
            CHECK((password IS NULL) <> (activation IS NULL))))");
        run(R"(CREATE TABLE IF NOT EXISTS course(
            number INTEGER PRIMARY KEY AUTOINCREMENT,
            id TEXT NOT NULL UNIQUE, name TEXT NOT NULL,
            teacher INTEGER NOT NULL REFERENCES account(number) ON DELETE RESTRICT))");
        run(R"(CREATE TABLE IF NOT EXISTS score(
            student INTEGER NOT NULL REFERENCES account(number) ON DELETE RESTRICT,
            course INTEGER NOT NULL REFERENCES course(number) ON DELETE RESTRICT,
            value REAL NOT NULL CHECK(value BETWEEN 0 AND 100),
            PRIMARY KEY(student,course)))");
        auto admin = run("SELECT 1 FROM account WHERE role='a'");
        if (!admin.next())
            run("INSERT INTO account(role,id,name,password) VALUES('a','admin','系统管理员',?)",
                {hashPassword("Admin@123456")});
        run("COMMIT");
    }
    catch (...)
    {
        db.rollback();
        throw;
    }
}

StudentManger::~StudentManger()
{
    QString connection = db.connectionName();
    db.close();
    db = QSqlDatabase();
    QSqlDatabase::removeDatabase(connection);
}

Account StudentManger::readAccount(const QSqlQuery& row)
{
    Account a;
    a.number = row.value("number").toLongLong();
    a.Role = row.value("role").toString().at(0).toLatin1();
    a.id = row.value("id").toString();
    a.name = row.value("name").toString();
    a.clas = row.value("clas").toString();
    a.active = !row.value("password").isNull();
    a.enabled = row.value("enabled").toBool();
    return a;
}

void StudentManger::logout()
{
    current = 0;
    version = 0;
}

Account StudentManger::login(char role, QString id, const QString& password)
{
    logout();
    auto row = run("SELECT * FROM account WHERE role=? AND id=?", {roleText(role), id.trimmed()});
    require(row.next() && row.value("enabled").toBool() && matches(password, row.value("password").toByteArray()),
            "登录失败，请检查角色、账号、密码及账号状态。");
    current = row.value("number").toLongLong();
    version = row.value("version").toInt();
    return readAccount(row);
}

Account StudentManger::check(const QByteArray& roles)
{
    auto row = run("SELECT * FROM account WHERE number=? AND version=? AND enabled=1 AND password IS NOT NULL",
                   {current, version});
    require(row.next(), "登录已失效，请退出后重新登录。");
    Account a = readAccount(row);
    require(roles.contains(a.Role), "当前账号没有此操作权限。");
    return a;
}

Account StudentManger::personal()
{
    return check("sta");
}

void StudentManger::checkPassword(const QString& password)
{
    require(password.size() >= 8 && password.size() <= 128 && !password.trimmed().isEmpty(),
            "请设置 8～128 位密码，不能全为空格。");
}

void StudentManger::registerAccount(char role, QString id, QString code, const QString& password)
{
    require(role == 's' || role == 't', "只能注册学生或老师账号。");
    checkPassword(password);
    auto row = run("SELECT number,activation FROM account WHERE role=? AND id=? AND enabled=1 AND password IS NULL",
                   {roleText(role), id.trimmed()});
    require(row.next() && matches(code.trimmed().toUpper(), row.value(1).toByteArray()),
            "编号或激活码无效，请确认档案已建立且尚未激活。");
    requireChange(run("UPDATE account SET password=?, activation=NULL WHERE number=? AND activation=? AND enabled=1",
                      {hashPassword(password), row.value(0), row.value(1)}));
}

void StudentManger::checkId(char role, const QString& id, qint64 except)
{
    validId(id);
    auto row = run("SELECT 1 FROM account WHERE role=? AND id=? AND number<>?",
                   {roleText(role), id, except});
    require(!row.next(), "该学号、工号或账号已被使用。");
}

void StudentManger::changeAccount(const QString& oldPassword, const QString& password, QString id)
{
    auto a = personal();
    auto row = run("SELECT password FROM account WHERE number=?", {current});
    require(row.next() && matches(oldPassword, row.value(0).toByteArray()), "原密码错误。");
    id = id.trimmed();
    require(a.Role == 'a' || id == a.id, "只能修改本人的密码。");
    checkId(a.Role, id, current);
    require(!password.isEmpty() || id != a.id, "请填写新密码或修改账号。");
    if (!password.isEmpty()) checkPassword(password);
    auto hash = password.isEmpty() ? row.value(0).toByteArray() : hashPassword(password);
    requireChange(run("UPDATE account SET id=?,password=?,version=version+1 WHERE number=? AND version=?",
                      {id, hash, current, version}));
    ++version;
}

vector<Account> StudentManger::accounts(char role)
{
    require(role == 's' || role == 't', "账号类型无效。");
    check(role == 's' ? "ta" : "a");
    auto row = run("SELECT * FROM account WHERE role=? ORDER BY id", {roleText(role)});
    vector<Account> result;
    while (row.next()) result.push_back(readAccount(row));
    return result;
}

Account StudentManger::target(qint64 number)
{
    auto me = check("ta");
    auto row = run("SELECT * FROM account WHERE number=?", {number});
    require(row.next(), "未找到该账号。");
    auto a = readAccount(row);
    require(a.Role == 's' || (me.Role == 'a' && a.Role == 't'), "没有管理此账号的权限。");
    return a;
}

QString StudentManger::addStudent(const Student& s)
{
    return saveAccount({0, QString::fromStdString(s.name), QString::fromStdString(s.id),
                        QString::fromStdString(s.clas), 's'});
}

QString StudentManger::addTeacher(const Teacher& t)
{
    return saveAccount({0, QString::fromStdString(t.name), QString::fromStdString(t.id), "", 't'});
}

QString StudentManger::saveAccount(Account a)
{
    require(a.Role == 's' || a.Role == 't', "账号类型无效。");
    check(a.Role == 's' ? "ta" : "a");
    a.id = a.id.trimmed();
    a.name = a.name.trimmed();
    a.clas = a.Role == 's' ? a.clas.trimmed() : QString("");
    checkId(a.Role, a.id, a.number);
    validText(a.name, "姓名");
    if (a.Role == 's') validText(a.clas, "班级");
    if (a.number)
    {
        require(target(a.number).Role == a.Role, "无法修改账号角色。");
        requireChange(run("UPDATE account SET id=?,name=?,clas=? WHERE number=?",
                          {a.id, a.name, a.clas, a.number}));
        return {};
    }
    QString code = QString::fromLatin1(randomBytes(8).toHex().toUpper());
    run("INSERT INTO account(role,id,name,clas,activation) VALUES(?,?,?,?,?)",
        {roleText(a.Role), a.id, a.name, a.clas, hashPassword(code)});
    return code;
}

QString StudentManger::resetPassword(qint64 number)
{
    target(number);
    QString code = QString::fromLatin1(randomBytes(8).toHex().toUpper());
    requireChange(run("UPDATE account SET password=NULL,activation=?,version=version+1 WHERE number=?",
                      {hashPassword(code), number}));
    return code;
}

void StudentManger::setEnabled(qint64 number, bool enabled)
{
    target(number);
    requireChange(run("UPDATE account SET enabled=?,version=version+1 WHERE number=?", {enabled, number}));
}

void StudentManger::deleteAccount(qint64 number)
{
    target(number);
    requireChange(run("DELETE FROM account WHERE number=?", {number}));
}

vector<Course> StudentManger::courses()
{
    check("t");
    auto row = run("SELECT c.number,c.id,c.name,c.teacher,a.name FROM course c "
                   "JOIN account a ON c.teacher=a.number ORDER BY c.id");
    vector<Course> result;
    while (row.next())
        result.push_back({row.value(0).toLongLong(), row.value(1).toString(), row.value(2).toString(),
                          row.value(3).toLongLong(), row.value(4).toString()});
    return result;
}

QList<QPair<qint64, QString>> StudentManger::teachers()
{
    check("t");
    auto row = run("SELECT number,id,name FROM account WHERE role='t' ORDER BY id");
    QList<QPair<qint64, QString>> list;
    while (row.next())
        list.append({row.value(0).toLongLong(), row.value(1).toString() + "   " + row.value(2).toString()});
    return list;
}

void StudentManger::saveCourse(Course c)
{
    auto me = check("t");
    if (!c.teacher) c.teacher = me.number;
    auto row = run("SELECT 1 FROM account WHERE role='t' AND number=?", {c.teacher});
    require(row.next(), "授课老师不存在，请刷新后重新选择。");
    c.id = c.id.trimmed();
    c.name = c.name.trimmed();
    validId(c.id);
    validText(c.name, "科目名称");
    if (!c.number)
        run("INSERT INTO course(id,name,teacher) VALUES(?,?,?)", {c.id, c.name, c.teacher});
    else
        requireChange(run("UPDATE course SET id=?,name=?,teacher=? WHERE number=?",
                          {c.id, c.name, c.teacher, c.number}));
}

void StudentManger::deleteCourse(qint64 number)
{
    check("t");
    requireChange(run("DELETE FROM course WHERE number=?", {number}));
}

vector<Score> StudentManger::scores(qint64 course)
{
    auto me = check("st");
    QString sql = "SELECT s.student,s.course,a.id,a.name,a.clas,c.id,c.name,s.value "
                  "FROM score s JOIN account a ON a.number=s.student JOIN course c ON c.number=s.course WHERE 1=1";
    QVariantList values;
    if (me.Role == 's')
    {
        sql += " AND s.student=?";
        values << me.number;
    }
    if (course)
    {
        sql += " AND s.course=?";
        values << course;
    }
    auto row = run(sql + " ORDER BY a.id,c.id", values);
    vector<Score> result;
    while (row.next())
        result.push_back({row.value(0).toLongLong(), row.value(1).toLongLong(), row.value(2).toString(),
                          row.value(3).toString(), row.value(4).toString(), row.value(5).toString(),
                          row.value(6).toString(), row.value(7).toDouble()});
    return result;
}

void StudentManger::checkScore(double score)
{
    require(isfinite(score) && score >= 0 && score <= 100, "成绩必须在 0～100 分之间。");
    require(abs(score * 100 - round(score * 100)) < 0.000001, "成绩最多保留两位小数。");
}

void StudentManger::saveScore(qint64 student, qint64 course, double score, bool edit)
{
    check("t");
    checkScore(score);
    auto row = run("SELECT 1 FROM account a, course c WHERE a.number=? AND a.role='s' AND c.number=?",
                   {student, course});
    require(row.next(), "请先选择有效的学生和科目。");
    if (edit)
        requireChange(run("UPDATE score SET value=? WHERE student=? AND course=?", {score, student, course}));
    else
        run("INSERT INTO score(student,course,value) VALUES(?,?,?)", {student, course, score});
}

void StudentManger::deleteScore(qint64 student, qint64 course)
{
    check("t");
    requireChange(run("DELETE FROM score WHERE student=? AND course=?", {student, course}));
}

// CSV 仅含学号、课程号、成绩三列，三列本身都不允许逗号和换行。
int StudentManger::importScores(const QString& file)
{
    check("t");
    QFile input(file);
    require(input.open(QIODevice::ReadOnly | QIODevice::Text), "无法打开文件。");
    QTextStream in(&input);
    require(in.readLine().trimmed() == "学号,课程号,成绩", "首行应为：学号,课程号,成绩");
    int line = 1, count = 0;
    run("BEGIN IMMEDIATE");
    try
    {
        while (!in.atEnd())
        {
            ++line;
            QString text = in.readLine().trimmed();
            if (text.isEmpty()) continue;
            auto fields = text.split(',');
            require(fields.size() == 3, "应有三列。");
            for (auto& field : fields)
            {
                field = field.trimmed();
                if (field.size() >= 2 && field.startsWith('"') && field.endsWith('"'))
                    field = field.mid(1, field.size() - 2);
            }
            auto row = run("SELECT a.number,c.number FROM account a,course c "
                           "WHERE a.role='s' AND a.id=? AND c.id=?", {fields[0], fields[1]});
            require(row.next(), "找不到学号或课程号。");
            bool ok;
            double value = fields[2].toDouble(&ok);
            require(ok, "分数格式错误。");
            saveScore(row.value(0).toLongLong(), row.value(1).toLongLong(), value, false);
            ++count;
        }
        require(input.error() == QFileDevice::NoError && count > 0, "文件读取失败或没有数据。");
        run("COMMIT");
        return count;
    }
    catch (const QString& message)
    {
        db.rollback();
        throw QString("第 %1 行：%2\n本次导入已全部撤销。").arg(line).arg(message);
    }
}
