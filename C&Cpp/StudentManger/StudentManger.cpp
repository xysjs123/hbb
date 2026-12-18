#include "StudentManger.h"
#include <QFile>
#include <QRegularExpression>
#include <QSqlError>
#include <QUuid>
#include <cmath>
#include <windows.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include <QSet>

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

    // 密码仅保存哈希。待激活的码另外用当前 Windows 用户的密钥加密，
    // 把验证哈希作为附加熵，旧版程序重置后也不会错误展示之前的码。
    QByteArray protectCode(QByteArray data, QByteArray hash, bool encrypt)
    {
        DATA_BLOB input{DWORD(data.size()),reinterpret_cast<BYTE*>(data.data())};
        DATA_BLOB extra{DWORD(hash.size()),reinterpret_cast<BYTE*>(hash.data())};
        DATA_BLOB output{};
        BOOL ok = encrypt
            ? CryptProtectData(&input,nullptr,&extra,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output)
            : CryptUnprotectData(&input,nullptr,&extra,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output);
        if (!ok)
        {
            if (encrypt) throw QString("Windows 无法保护激活码，本次操作未完成。");
            return {};
        }
        QByteArray result(reinterpret_cast<char*>(output.pbData),output.cbData);
        SecureZeroMemory(output.pbData,output.cbData);
        LocalFree(output.pbData);
        return result;
    }

    struct NewCode
    {
        QString text = "AC" + QString::fromLatin1(randomBytes(8).toHex().toUpper());
        QByteArray hash = hashPassword(text);
        QByteArray encrypted = protectCode(text.toLatin1(),hash,true);
    };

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
        auto column = run("SELECT 1 FROM pragma_table_info('account') WHERE name='protected_code'");
        if (!column.next()) run("ALTER TABLE account ADD COLUMN protected_code BLOB");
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
        setupAudit();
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
    bool loggedIn = current != 0;
    current = 0;
    version = 0;
    if (loggedIn)
    {
        logEvent("退出登录", "结束会话");
        run("DELETE FROM session_user");
    }
}

Account StudentManger::login(char role, QString id, const QString& password)
{
    logout();
    auto row = run("SELECT * FROM account WHERE role=? AND id=?", {roleText(role), id.trimmed()});
    require(row.next() && row.value("enabled").toBool() && matches(password, row.value("password").toByteArray()),
            "登录失败，请检查角色、账号、密码及账号状态。");
    run("INSERT OR REPLACE INTO session_user(slot,number) VALUES(1,?)", {row.value("number")});
    logEvent("登录", "验证成功");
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
    requireChange(run("UPDATE account SET password=?, activation=NULL,protected_code=NULL WHERE number=? AND activation=? AND enabled=1",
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
    NewCode code;
    run("INSERT INTO account(role,id,name,clas,activation,protected_code) VALUES(?,?,?,?,?,?)",
        {roleText(a.Role), a.id, a.name, a.clas, code.hash, code.encrypted});
    return code.text;
}

QString StudentManger::resetPassword(qint64 number)
{
    target(number);
    NewCode code;
    requireChange(run("UPDATE account SET password=NULL,activation=?,protected_code=?,version=version+1 WHERE number=?",
                      {code.hash,code.encrypted,number}));
    return code.text;
}

QList<Activation> StudentManger::pendingCodes(char role, const QList<qint64>& numbers)
{
    require(role=='s' || role=='t',"账号类型无效。");
    check(role=='s' ? "ta" : "a");
    QSet<qint64> selected(numbers.begin(),numbers.end());
    QList<Activation> result;
    auto row = run("SELECT * FROM account WHERE role=? AND password IS NULL AND enabled=1 ORDER BY id",
                   {roleText(role)});
    while (row.next())
    {
        auto account = readAccount(row);
        if (!selected.contains(account.number)) continue;
        QByteArray encrypted = row.value("protected_code").toByteArray();
        QString code;
        if (!encrypted.isEmpty())
            code = QString::fromLatin1(protectCode(encrypted,row.value("activation").toByteArray(),false));
        result.append({account,code});
    }
    return result;
}

QList<Activation> StudentManger::activationCodes(char role, const QList<qint64>& numbers)
{
    auto list = pendingCodes(role,numbers);
    if (!list.isEmpty())
        logEvent("查看激活码",QString("%1 · %2 人").arg(role=='s' ? "学生" : "老师").arg(list.size()));
    return list;
}

int StudentManger::reissueMissing(char role, const QList<qint64>& numbers)
{
    run("BEGIN IMMEDIATE");
    try
    {
        int count = 0;
        for (const auto& entry : pendingCodes(role,numbers))
        {
            if (!entry.code.isEmpty()) continue;
            resetPassword(entry.account.number);
            ++count;
        }
        if (count) logEvent("补发激活码",QString("待激活账号 · %1 人").arg(count));
        run("COMMIT");
        return count;
    }
    catch (...)
    {
        db.rollback();
        throw;
    }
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

// 管理员确认删除时只需要知道涉及的学生及记录条数。
QList<StudentRemoval> StudentManger::previewStudentDeletion(const QList<qint64>& numbers)
{
    check("a");
    require(!numbers.isEmpty(),"请先选择学生。");
    QSet<qint64> seen;
    QList<StudentRemoval> result;
    for (qint64 number : numbers)
    {
        require(!seen.contains(number),"所选学生重复，请重新选择。");
        seen.insert(number);
        auto row = run("SELECT id,name,clas,(SELECT COUNT(*) FROM score WHERE student=account.number) "
                       "FROM account WHERE number=? AND role='s'",{number});
        require(row.next(),"学生档案已变化，请刷新后重新选择。");
        result.append({number,row.value(0).toString(),row.value(1).toString(),
                       row.value(2).toString(),row.value(3).toInt()});
    }
    return result;
}

void StudentManger::deleteStudents(const QList<StudentRemoval>& confirmed)
{
    run("BEGIN IMMEDIATE");
    try
    {
        // 重新核对确认框显示时的身份与条数，不在等待确认期间锁住数据库。
        QList<qint64> numbers;
        for (const auto& item : confirmed) numbers << item.number;
        const auto latest = previewStudentDeletion(numbers);
        int total = 0;
        for (int i = 0; i < latest.size(); ++i)
        {
            const auto& a = latest[i];
            const auto& b = confirmed[i];
            require(a.id==b.id && a.name==b.name && a.clas==b.clas && a.scoreCount==b.scoreCount,
                    "学生资料或成绩数量已变化，本次未删除。请刷新后重新确认。");
            total += a.scoreCount;
        }
        for (const auto& item : latest)
        {
            // 先删成绩，让日志触发器仍能取得学号和姓名。其他删除入口保留外键保护。
            auto removed = run("DELETE FROM score WHERE student=?", {item.number});
            require(removed.numRowsAffected()==item.scoreCount,"关联成绩删除不完整，已撤销本次操作。");
            requireChange(run("DELETE FROM account WHERE number=? AND role='s'", {item.number}));
        }
        logEvent(latest.size()==1 ? "删除学生账号" : "批量删除学生账号",
                 QString("学生档案及账号 %1 个，关联成绩 %2 条").arg(latest.size()).arg(total));
        run("COMMIT");
    }
    catch (...)
    {
        db.rollback();
        throw;
    }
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

// 成绩用学生和课程的组合定位，其他类型只使用第一个内部编号。
void StudentManger::deleteBatch(RecordType type, const QList<QPair<qint64,qint64>>& keys)
{
    require(!keys.isEmpty(),"请勾选要删除的记录。");
    run("BEGIN IMMEDIATE");
    int index = 0;
    try
    {
        QString name;
        for (const auto& key : keys)
        {
            ++index;
            switch (type)
            {
                case RecordType::Student:
                case RecordType::Teacher:
                {
                    bool student = type == RecordType::Student;
                    name = student ? "学生档案" : "老师档案";
                    require(target(key.first).Role == (student ? 's' : 't'),"档案类型不一致。");
                    deleteAccount(key.first);
                    break;
                }
                case RecordType::Course:
                    name = "科目";
                    deleteCourse(key.first);
                    break;
                case RecordType::Score:
                    name = "成绩";
                    deleteScore(key.first,key.second);
                    break;
                default: throw QString("记录类型无效。");
            }
        }
        logEvent("批量删除",QString("%1 · %2 条").arg(name).arg(keys.size()));
        run("COMMIT");
    }
    catch (const QString& error)
    {
        db.rollback();
        throw QString("第 %1 条所选记录：%2\n本批次已全部撤销。").arg(index).arg(error);
    }
    catch (...)
    {
        db.rollback();
        throw;
    }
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
        logEvent("导入成绩", QString("CSV · 新增 %1 条").arg(count));
        run("COMMIT");
        return count;
    }
    catch (const QString& message)
    {
        db.rollback();
        throw QString("第 %1 行：%2\n本次导入已全部撤销。").arg(line).arg(message);
    }
}
