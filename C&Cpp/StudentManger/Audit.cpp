#include "StudentManger.h"

// 每个数据库连接只有自己的登录身份。临时触发器与业务写入共用同一事务，
// 导入中途回滚时，对应的成绩日志也会撤销。
void StudentManger::setupAudit()
{
    run(R"(CREATE TABLE IF NOT EXISTS audit(
        seq INTEGER PRIMARY KEY AUTOINCREMENT,
        stamp TEXT NOT NULL DEFAULT (datetime('now','localtime')),
        actor TEXT NOT NULL, action TEXT NOT NULL, detail TEXT NOT NULL,
        marks TEXT NOT NULL DEFAULT ''))");
    run("CREATE TEMP TABLE session_user(slot INTEGER PRIMARY KEY,number INTEGER)");
    run(R"(CREATE TEMP VIEW actor AS
        SELECT CASE role WHEN 's' THEN '学生' WHEN 't' THEN '老师' ELSE '管理员' END
        || ' ' || id || ' · ' || name || ' (#' || number || ')' AS who
        FROM main.account WHERE number=(SELECT number FROM session_user WHERE slot=1))");

    const QString person = "CASE %1.role WHEN 's' THEN '学生' WHEN 't' THEN '老师' ELSE '管理员' END "
                           "|| ' ' || %1.id || ' ' || %1.name || ' ' || %1.clas || ' (#' || %1.number || ')'";
    const QString course = "%1.id || ' ' || %1.name || ' · 教师 ' || "
                           "(SELECT id FROM account WHERE number=%1.teacher) || ' (#' || %1.number || ')'";
    const QString score = "(SELECT id || ' ' || name FROM account WHERE number=%1.student) "
                          "|| ' / ' || (SELECT id || ' ' || name FROM course WHERE number=%1.course) "
                          "|| ' (#' || %1.student || '/#' || %1.course || ')'";
    // 仅用固定的 SQL 表达式生成触发器，人员与科目名称在触发器执行时读取。
    auto trigger = [this](QString table, QString event, QString action, QString detail,
                          QString marks = "''", QString actor = "(SELECT who FROM actor)")
    {
        run(QString("CREATE TEMP TRIGGER audit_%1_%2 AFTER %2 ON main.%1 BEGIN "
                    "INSERT INTO audit(actor,action,detail,marks) VALUES(%3,%4,%5,%6); END")
            .arg(table,event,actor,action,detail,marks));
    };
    trigger("account","INSERT","'新增档案'",person.arg("NEW"));
    trigger("account","DELETE","'删除档案'",person.arg("OLD"));
    QString activation = "OLD.password IS NULL AND NEW.password IS NOT NULL";
    trigger("account","UPDATE",
        "CASE WHEN " + activation + " THEN '注册激活' "
        "WHEN NEW.activation IS NOT OLD.activation THEN '重置密码' "
        "WHEN NEW.enabled IS NOT OLD.enabled THEN CASE NEW.enabled WHEN 1 THEN '启用账号' ELSE '停用账号' END "
        "WHEN NEW.id<>OLD.id AND NEW.password IS NOT OLD.password THEN '修改账号及密码' "
        "WHEN NEW.password IS NOT OLD.password THEN '修改密码' ELSE '编辑资料' END",
        person.arg("OLD") + " || CASE WHEN NEW.name<>OLD.name OR NEW.id<>OLD.id OR NEW.clas<>OLD.clas "
        "THEN ' → ' || " + person.arg("NEW") + " ELSE '' END", "''",
        "CASE WHEN " + activation + " THEN " + person.arg("NEW") + " ELSE (SELECT who FROM actor) END");
    trigger("course","INSERT","'新增科目'",course.arg("NEW"));
    trigger("course","DELETE","'删除科目'",course.arg("OLD"));
    trigger("course","UPDATE","'修改科目'",course.arg("OLD") + " || ' → ' || " + course.arg("NEW"));
    trigger("score","INSERT","'录入成绩'",score.arg("NEW"),"printf('%g',NEW.value)");
    trigger("score","UPDATE","'修改成绩'",score.arg("NEW"),"printf('%g → %g',OLD.value,NEW.value)");
    trigger("score","DELETE","'删除成绩'",score.arg("OLD"),"printf('%g → 已删除',OLD.value)");
}

void StudentManger::logEvent(const QString& action, const QString& detail)
{
    run("INSERT INTO audit(actor,action,detail) SELECT who,?,? FROM actor", {action,detail});
}

void StudentManger::logExport(bool pdf, int count)
{
    check("t");
    logEvent(pdf ? "生成报表" : "导出成绩", QString("%1 条记录").arg(count));
}

QList<QStringList> StudentManger::history(const QString& keyword, int days)
{
    auto me = check("at");
    // 管理员能看到操作对象，但分数变化仅提供给老师。
    QString sql = "SELECT stamp,actor,action,detail";
    if (me.Role == 't') sql += ",marks";
    sql += " FROM audit WHERE 1=1";
    if (me.Role == 't') sql += " AND marks<>''";
    QVariantList values;
    if (days > 0)
    {
        sql += " AND stamp>=date('now','localtime',?)";
        values << QString("-%1 days").arg(days - 1);
    }
    if (!keyword.trimmed().isEmpty())
    {
        sql += " AND instr(lower(stamp||' '||actor||' '||action||' '||detail),lower(?))>0";
        values << keyword.trimmed();
    }
    auto row = run(sql + " ORDER BY seq DESC", values);
    QList<QStringList> result;
    while (row.next())
    {
        QStringList item;
        for (int i = 0; i < (me.Role == 't' ? 5 : 4); ++i) item << row.value(i).toString();
        result << item;
    }
    return result;
}
