#include "Window.h"
#include <QPdfWriter>

void Window::coursePage()
{
    makeTable({"课程号","科目","授课老师"}, "搜索课程号、科目或老师");
    subjects = manager.courses();
    for (const auto& c : subjects) addRow({c.id, c.name, c.teacherName});
    filter();
    tools->addWidget(button("新增科目", [this]{ editCourse({}); }, "primary"));
    tools->addWidget(button("编辑", [this]{ editCourse(subjects[selected()]); }));
    tools->addWidget(button("删除", [this]
    {
        auto course = subjects[selected()];
        if (!confirm("确定删除 " + course.id + " " + course.name + "？")) return;
        manager.deleteCourse(course.number);
        refresh();
    }, "danger"));
}

void Window::editCourse(Course c)
{
    QDialog box(this);
    box.setWindowTitle(c.number ? "编辑科目" : "新增科目");
    auto layout = new QVBoxLayout(&box);
    auto id = input("例如 M001"), name = input("例如 高等数学");
    id->setText(c.id);
    name->setText(c.name);
    layout->addWidget(label("课程号"));
    layout->addWidget(id);
    layout->addWidget(label("科目名称"));
    layout->addWidget(name);
    layout->addWidget(label("授课老师"));
    auto teacher = new QComboBox(&box);
    for (const auto& item : manager.teachers()) teacher->addItem(item.second, item.first);
    teacher->setCurrentIndex(teacher->findData(c.number ? c.teacher : user.number));
    layout->addWidget(teacher);
    submit(box, layout, [=]() mutable
    {
        c.id = id->text();
        c.name = name->text();
        c.teacher = teacher->currentData().toLongLong();
        manager.saveCourse(c);
    });
    if (box.exec()) refresh();
}

void Window::scorePage()
{
    bool teacher = user.Role == 't';
    QStringList headers;
    if (teacher) headers << "学号" << "姓名" << "班级";
    headers << "课程号" << "考试科目" << "成绩" << "等级";
    makeTable(headers, teacher ? "搜索学号、姓名、班级或科目" : "搜索科目或课程号");
    records = manager.scores();
    for (const auto& s : records)
    {
        QStringList row;
        if (teacher) row << s.id << s.name << s.clas;
        row << s.courseId << s.subject << QString::number(s.score) << s.level();
        addRow(row);
    }
    filter();
    if (!teacher) return;
    tools->addWidget(button("录入成绩", [this]{ editScore(false); }, "primary"));
    tools->addWidget(button("修改", [this]{ editScore(true); }));
    tools->addWidget(button("删除", [this]
    {
        auto s = records[selected()];
        if (!confirm("删除 " + s.name + "（" + s.id + "）的「" + s.subject + "」成绩？")) return;
        manager.deleteScore(s.student,s.course);
        refresh();
    }, "danger"));
    auto actions = new QHBoxLayout;
    body->addLayout(actions);
    actions->addWidget(button("导入 CSV", [this]
    {
        QString file = QFileDialog::getOpenFileName(this, "导入成绩（首行：学号,课程号,成绩）", {}, "CSV (*.csv)");
        if (file.isEmpty()) return;
        int total = manager.importScores(file);
        QMessageBox::information(this,"导入成功",QString("已新增 %1 条成绩。").arg(total));
        search->clear();
        refresh();
    }));
    actions->addWidget(button("导出 CSV", [this]{ exportScores(); }));
    actions->addWidget(button("生成 PDF 报表", [this]{ report(); }));
    actions->addStretch();
    actions->addWidget(label("导出与报表使用当前筛选结果", "hint"));
}

void Window::editScore(bool edit)
{
    Score s;
    if (edit) s = records[selected()];
    auto students = manager.accounts('s');
    auto courses = manager.courses();
    if (students.empty() || courses.empty()) throw QString("请先在学生账号和科目管理中建立档案。");
    QDialog box(this);
    box.setWindowTitle(edit ? "修改成绩" : "录入成绩");
    auto form = new QVBoxLayout(&box);
    auto student = new QComboBox;
    auto subject = new QComboBox;
    for (const auto& a : students)
        student->addItem(a.id + "   " + a.name + "   " + a.clas, a.number);
    for (const auto& c : courses) subject->addItem(c.id + "   " + c.name, c.number);
    for (auto menu : {student,subject})
    {
        menu->setMinimumContentsLength(24);
        menu->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        menu->setEnabled(!edit);
    }
    student->setCurrentIndex(student->findData(s.student));
    subject->setCurrentIndex(subject->findData(s.course));
    student->setPlaceholderText("请选择学生");
    subject->setPlaceholderText("请选择科目");
    auto score = input("0～100，最多两位小数");
    if (edit) score->setText(QString::number(s.score));
    form->addWidget(label("学生"));
    form->addWidget(student);
    form->addWidget(label("科目"));
    form->addWidget(subject);
    form->addWidget(label("成绩"));
    form->addWidget(score);
    submit(box, form, [=]
    {
        bool ok;
        double value = score->text().toDouble(&ok);
        if (!ok) throw QString("请填写有效的数字成绩。");
        manager.saveScore(student->currentData().toLongLong(), subject->currentData().toLongLong(), value, edit);
    });
    if (box.exec()) refresh();
}

void Window::exportScores()
{
    if (manager.personal().Role != 't') throw QString("只有老师可以导出成绩。");
    QString path = QFileDialog::getSaveFileName(this, "导出当前成绩", "成绩.csv", "CSV (*.csv)");
    if (path.isEmpty()) return;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) throw file.errorString();
    QTextStream out(&file);
    out.setGenerateByteOrderMark(true);
    out << "学号,课程号,成绩\n";
    int total = 0;
    for (int i = 0; i < table->rowCount(); ++i)
    {
        if (table->isRowHidden(i)) continue;
        const auto& s = records[i];
        out << s.id << "," << s.courseId << "," << QString::number(s.score) << "\n";
        ++total;
    }
    out.flush();
    if (out.status() != QTextStream::Ok || !file.commit()) throw QString("导出失败，请检查文件是否被占用。");
    manager.logExport(false, total);
    QMessageBox::information(this, "已导出", "CSV 已保存。使用表格软件打开时，请将编号列设为文本。");
}

void Window::report()
{
    if (manager.personal().Role != 't') throw QString("只有老师可以生成报表。");
    QMap<QString, QList<double>> groups;
    QString detail;
    int total = 0;
    for (int i = 0; i < table->rowCount(); ++i)
    {
        if (table->isRowHidden(i)) continue;
        const auto& s = records[i];
        groups[s.courseId + " " + s.subject].append(s.score);
        ++total;
        detail += "<tr>";
        for (int col = 0; col < table->columnCount(); ++col)
            detail += "<td>" + table->item(i,col)->text().toHtmlEscaped() + "</td>";
        detail += "</tr>";
    }
    if (!total) throw QString("当前筛选结果为空。");
    QString path = QFileDialog::getSaveFileName(this,"保存成绩报表","成绩报表.pdf","PDF (*.pdf)");
    if (path.isEmpty()) return;
    QString html = "<style>body{font-family:'Microsoft YaHei UI';color:#173d3b;font-size:10pt;}"
                   "th{background:#d9ebe4;}td,th{padding:5px;border:1px solid #c9dbd5;}"
                   "table{border-collapse:collapse;width:100%;}</style><h1>学生成绩报表</h1>";
    html += QDate::currentDate().toString("yyyy-MM-dd") + "　共 " + QString::number(total) + " 条　筛选条件："
            + (search->text().trimmed().isEmpty() ? "全部" : search->text().toHtmlEscaped());
    html += "<h2>科目统计</h2><table><thead><tr><th>科目</th><th>人数</th><th>平均分</th>"
            "<th>最低分</th><th>最高分</th><th>及格率</th></tr></thead>";
    for (auto it = groups.cbegin(); it != groups.cend(); ++it)
    {
        double sum = 0, low = 100, high = 0;
        int passed = 0;
        for (double value : it.value())
        {
            sum += value;
            low = qMin(low,value);
            high = qMax(high,value);
            if (value >= 60) ++passed;
        }
        auto n = it.value().size();
        html += QString("<tr><td>%1</td><td>%2</td><td>%3</td><td>%4</td><td>%5</td><td>%6%</td></tr>")
                .arg(it.key().toHtmlEscaped(), QString::number(n), QString::number(sum/n,'f',2),
                     QString::number(low), QString::number(high), QString::number(100.0*passed/n,'f',1));
    }
    html += "</table><h2>成绩明细</h2><table><thead><tr>";
    for (int col = 0; col < table->columnCount(); ++col)
        html += "<th>" + table->horizontalHeaderItem(col)->text() + "</th>";
    html += "</tr></thead>" + detail + "</table>";
    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly)) throw output.errorString();
    {
        QPdfWriter pdf(&output);
        pdf.setPageSize(QPageSize(QPageSize::A4));
        pdf.setResolution(96);
        QTextDocument doc;
        doc.setHtml(html);
        doc.print(&pdf);
    }
    if (!output.commit()) throw QString("保存报表失败。");
    manager.logExport(true, total);
    QMessageBox::information(this, "已生成", "报表已保存。");
}
