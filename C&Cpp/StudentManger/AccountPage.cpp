#include "Window.h"

void Window::showCode(const QString& code)
{
    QDialog box(this);
    box.setWindowTitle("领取激活码");
    auto layout = new QVBoxLayout(&box);
    layout->setContentsMargins(26,24,26,24);
    layout->setSpacing(15);
    layout->addWidget(label("一次性激活码", "heading"));
    layout->addWidget(label("请单独交给本人，在注册页面设置密码。\n激活前可从账号管理页再次查看或导出。", "hint"));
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

void Window::saveCodes(char role, const QList<qint64>& numbers)
{
    QWidget* parent = QApplication::activeModalWidget();
    if (!parent) parent = this;
    auto file = QFileDialog::getSaveFileName(parent,"保存可用的激活码",
        role=='s' ? "学生激活码.csv" : "老师激活码.csv","CSV (*.csv)");
    if (file.isEmpty()) return;
    if (!file.endsWith(".csv",Qt::CaseInsensitive)) throw QString("请使用 .csv 文件扩展名。");
    int count = manager.exportCodes(file,role,numbers);
    QString message = QString("已导出 %1 个激活码。文件含明文激活码，请单独分发。").arg(count);
    if (count < numbers.size())
        message += QString("\n跳过 %1 个不可用账号，可在“查看激活码”中检查。").arg(numbers.size()-count);
    QMessageBox::information(parent,"导出成功",message);
}

void Window::showCodes(char role, const QList<qint64>& numbers, bool imported)
{
    QDialog box(this);
    box.resize(755,490);
    box.setWindowTitle(imported ? "批量建档成功" : "查看激活码");
    auto layout = new QVBoxLayout(&box);
    layout->setSpacing(12);
    layout->setContentsMargins(20,20,20,20);
    auto title = label("","heading");
    auto info = label("","hint");
    info->setWordWrap(true);
    layout->addWidget(title);
    layout->addWidget(info);
    auto list = new QTableWidget;
    QStringList headers = {role=='s' ? "学号" : "工号","姓名"};
    if (role=='s') headers << "班级";
    headers << "一次性激活码";
    list->setColumnCount(headers.size());
    list->setHorizontalHeaderLabels(headers);
    list->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    list->horizontalHeader()->setSectionResizeMode(headers.size()-1,QHeaderView::Fixed);
    list->setColumnWidth(headers.size()-1,225);
    list->verticalHeader()->hide();
    list->verticalHeader()->setDefaultSectionSize(38);
    list->setAlternatingRowColors(true);
    list->setShowGrid(false);
    list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    list->setSelectionBehavior(QAbstractItemView::SelectRows);
    list->setSelectionMode(QAbstractItemView::SingleSelection);
    layout->addWidget(list);
    QList<qint64> missing;
    QList<Activation> entries;
    auto actions = new QHBoxLayout;
    layout->addLayout(actions);
    auto reload = [&]
    {
        entries = manager.activationCodes(role,numbers);
        missing.clear();
        list->setRowCount(0);
        list->setRowCount(entries.size());
        for (int i=0; i<entries.size(); ++i)
        {
            const auto& item = entries[i];
            if (item.code.isEmpty()) missing << item.account.number;
            QStringList row = {item.account.id,item.account.name};
            if (role=='s') row << item.account.clas;
            row << (item.code.isEmpty() ? "原码不可读 · 可补发" : item.code);
            for (int j=0; j<row.size(); ++j)
            {
                auto cell = new QTableWidgetItem(row[j]);
                cell->setTextAlignment(Qt::AlignCenter);
                cell->setToolTip(row[j]);
                list->setItem(i,j,cell);
            }
        }
        title->setText(QString("%1 · %2 个待激活账号").arg(imported ? "本次导入" : "当前筛选范围").arg(entries.size()));
        info->setText(missing.isEmpty() ? "选中一行复制，或导出本页全部可用码。账号激活后，原码自动失效。"
            : QString("%1 个旧版或异机账号的原码无法读取。补发只会替换这些账号的码。").arg(missing.size()));
    };
    reload();
    QPushButton* reissue = button("补发缺失码",[&]
    {
        if (QMessageBox::question(&box,"确认补发",
            QString("为 %1 个原码不可读的待激活账号生成新码？这些账号的原码将失效。").arg(missing.size()),
            QMessageBox::Yes|QMessageBox::No,QMessageBox::No) != QMessageBox::Yes) return;
        QApplication::setOverrideCursor(Qt::WaitCursor);
        auto restore = qScopeGuard([]{ QApplication::restoreOverrideCursor(); });
        manager.reissueMissing(role,missing);
        reload();
        reissue->setVisible(!missing.isEmpty());
    });
    reissue->setVisible(!missing.isEmpty());
    actions->addWidget(reissue);
    actions->addWidget(button("复制所选激活码",[&]
    {
        int i = list->currentRow();
        if (i < 0) throw QString("请先选择一行。");
        const auto& item = entries.at(i);
        auto current = manager.activationCodes(role,{item.account.number});
        if (current.isEmpty() || current.first().code.isEmpty() || current.first().code!=item.code)
            throw QString("当前码不可用，请重新查看或补发。");
        QApplication::clipboard()->setText(item.code);
        info->setText("已复制 " + item.account.id + " 的激活码。");
    }));
    actions->addStretch();
    actions->addWidget(button("导出激活码",[&]{ saveCodes(role,numbers); },"primary"));
    actions->addWidget(button("完成",[&box]{ box.accept(); }));
    box.exec();
}

bool Window::confirmStudentDeletion(const QList<qint64>& numbers)
{
    const auto students = manager.previewStudentDeletion(numbers);
    int scoreCount = 0;
    QStringList preview;
    for (const auto& student : students)
    {
        scoreCount += student.scoreCount;
        if (preview.size()<5)
            preview << QString("%1  %2（%3） · %4 条成绩")
                       .arg(student.id,student.name,student.clas).arg(student.scoreCount);
    }
    if (students.size()>5) preview << QString("另有 %1 名学生").arg(students.size()-5);
    QString question = QString("将永久删除 %1 名学生的档案和账号，同时删除 %2 条关联成绩。")
                       .arg(students.size()).arg(scoreCount);
    if (!confirm(question + "\n\n" + preview.join("\n") + "\n\n此操作无法撤销，确定删除吗？"))
        return false;
    manager.deleteStudents(students);
    return true;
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
    if (student)
    {
        tools->addWidget(button("导入 CSV", [this]
        {
            QString file = QFileDialog::getOpenFileName(this, "导入学生（学号,姓名,班级）", {}, "CSV (*.csv)");
            if (file.isEmpty()) return;
            QApplication::setOverrideCursor(Qt::WaitCursor);
            auto restore = qScopeGuard([]{ QApplication::restoreOverrideCursor(); });
            auto codes = manager.importStudents(file);
            QApplication::restoreOverrideCursor();
            restore.dismiss();
            search->clear();
            refresh();
            QSet<QString> imported;
            for (const auto& row : codes) imported.insert(row[0]);
            QList<qint64> numbers;
            for (const auto& a : people)
                if (imported.contains(a.id)) numbers << a.number;
            showCodes('s',numbers,true);
        }));
        tools->addWidget(button("导出 CSV", [this]
        {
            QList<qint64> ids;
            for (int i=0; i<table->rowCount(); ++i)
                if (!table->isRowHidden(i)) ids << people[i].number;
            if (ids.isEmpty()) throw QString("当前没有可导出的学生。");
            auto file = QFileDialog::getSaveFileName(this,"导出筛选后的学生档案","学生档案.csv","CSV (*.csv)");
            if (file.isEmpty()) return;
            manager.exportStudents(file, ids);
            QMessageBox::information(this,"导出成功",QString("已保存 %1 份档案，不含密码及激活码。").arg(ids.size()));
        }));
    }

    auto pending = [this]
    {
        QList<qint64> numbers;
        for (int i = 0; i<table->rowCount(); ++i)
            if (!table->isRowHidden(i) && !people[i].active && people[i].enabled)
                numbers << people[i].number;
        if (numbers.isEmpty()) throw QString("当前范围内没有启用中的待激活账号。");
        return numbers;
    };
    auto codes = new QHBoxLayout;
    codes->addWidget(label("当前筛选范围 · 仅待激活账号","hint"));
    codes->addStretch();
    codes->addWidget(button("查看激活码",[=]{ showCodes(role,pending()); }));
    codes->addWidget(button("导出激活码",[=]{ saveCodes(role,pending()); }));
    body->addLayout(codes);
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
        if (user.Role=='a' && a.Role=='s')
        {
            if (!confirmStudentDeletion({a.number})) return;
        }
        else
        {
            if (!confirm("永久删除 " + a.name + "（" + a.id + "）的档案和账号？此操作无法撤销。")) return;
            manager.deleteAccount(a.number);
        }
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
