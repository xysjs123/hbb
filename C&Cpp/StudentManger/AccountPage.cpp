#include "Window.h"

void Window::showCode(const QString& code)
{
    QDialog box(this);
    box.setWindowTitle("领取激活码");
    auto layout = new QVBoxLayout(&box);
    layout->setContentsMargins(26,24,26,24);
    layout->setSpacing(15);
    layout->addWidget(label("一次性激活码", "heading"));
    layout->addWidget(label("请单独交给本人，在注册页面设置密码。\n关闭此窗口后如有遗失，请重新重置密码。", "hint"));
    auto field = input("");
    field->setReadOnly(true);
    field->setText(code);
    layout->addWidget(field);
    layout->addWidget(button("复制激活码", [=]
    {
        QApplication::clipboard()->setText(code);
        field->selectAll();
    }));
    layout->addWidget(button("完成", [&box]{ box.accept(); }, "primary"));
    box.exec();
}

void Window::accountPage(char role)
{
    bool student = role == 's';
    QString person = student ? "学生" : "老师";
    QStringList titles = {student ? "学号" : "工号", "姓名"};
    if (student) titles << "班级";
    titles << "注册状态" << "账号状态";
    makeTable(titles, student ? "搜索学号、姓名或班级" : "搜索工号或姓名");
    people = manager.accounts(role);
    for (const auto& a : people)
    {
        QStringList row = {a.id, a.name};
        if (student) row << a.clas;
        row << (a.active ? "已激活" : "待激活") << (a.enabled ? "正常" : "已停用");
        addRow(row);
    }
    filter();
    tools->addWidget(button("新增" + person, [this,role]
    {
        Account a;
        a.Role = role;
        editAccount(a);
    }, "primary"));

    auto actions = new QHBoxLayout;
    body->addLayout(actions);
    actions->addWidget(button("编辑资料", [this]{ editAccount(people[selected()]); }));
    actions->addWidget(button("重置密码", [this]
    {
        auto a = people[selected()];
        if (!confirm("为 " + a.name + "（" + a.id + "）生成新激活码？原密码和激活码将失效。")) return;
        showCode(manager.resetPassword(a.number));
        refresh();
    }));
    actions->addWidget(button("停用 / 启用", [this]
    {
        auto a = people[selected()];
        QString action = a.enabled ? "停用" : "启用";
        if (!confirm("确定" + action + " " + a.name + "（" + a.id + "）的账号？")) return;
        manager.setEnabled(a.number,!a.enabled);
        refresh();
    }));
    actions->addStretch();
    actions->addWidget(button("删除档案", [this]
    {
        auto a = people[selected()];
        if (!confirm("永久删除 " + a.name + "（" + a.id + "）的档案和账号？此操作无法撤销。")) return;
        manager.deleteAccount(a.number);
        refresh();
    }, "danger"));
}

void Window::editAccount(Account a)
{
    bool student = a.Role == 's';
    QDialog box(this);
    box.setWindowTitle(a.number ? "编辑资料" : "新增档案");
    auto layout = new QVBoxLayout(&box);
    auto id = input(student ? "请输入学号" : "请输入工号");
    id->setText(a.id);
    auto name = input("请输入姓名");
    name->setText(a.name);
    layout->addWidget(label(student ? "学号" : "工号", "heading"));
    layout->addWidget(id);
    layout->addWidget(label("姓名"));
    layout->addWidget(name);
    QLineEdit* clas = nullptr;
    if (student)
    {
        clas = input("请输入班级");
        clas->setText(a.clas);
        layout->addWidget(label("班级"));
        layout->addWidget(clas);
    }
    layout->addWidget(label(a.number ? "修改编号后，请使用新编号登录。" : "保存后将生成一次性激活码。", "hint"));
    QString code;
    submit(box, layout, [=,&code]() mutable
    {
        a.id = id->text();
        a.name = name->text();
        if (student) a.clas = clas->text();
        if (a.number) manager.saveAccount(a);
        else if (student) code = manager.addStudent(Student_Account(a).s);
        else code = manager.addTeacher(Teacher_Account(a).t);
    });
    if (!box.exec()) return;
    if (!code.isEmpty()) showCode(code);
    refresh();
}

void Window::personalPage()
{
    body->addWidget(label("基本资料由老师或管理员维护。", "hint"));
    auto form = new QFormLayout;
    form->setVerticalSpacing(20);
    form->setHorizontalSpacing(30);
    form->addRow("姓名", label(user.name, "heading"));
    form->addRow("学号", label(user.id, "heading"));
    form->addRow("班级", label(user.clas, "heading"));
    body->addLayout(form);
    body->addStretch();
}

void Window::passwordPage()
{
    bool admin = user.Role == 'a';
    auto form = new QFormLayout;
    form->setVerticalSpacing(15);
    form->setHorizontalSpacing(18);
    auto id = input("登录账号");
    id->setText(user.id);
    id->setReadOnly(!admin);
    auto old = input("请输入原密码", true);
    auto pass = input(admin ? "只改账号时可留空" : "8～128 位", true);
    auto again = input("再次输入新密码", true);
    for (auto field : {id,old,pass,again}) field->setMaximumWidth(370);
    form->addRow("登录账号", id);
    form->addRow("原密码", old);
    form->addRow("新密码", pass);
    form->addRow("确认密码", again);
    form->addRow("", button("保存并重新登录", [=]
    {
        if (pass->text() != again->text()) throw QString("两次密码不一致。");
        manager.changeAccount(old->text(), pass->text(), id->text());
        QMessageBox::information(this, "保存成功", "账号信息已更新，请重新登录。");
        showLogin();
    }, "primary"));
    body->addLayout(form);
    body->addStretch();
}
