#include "Window.h"

using namespace std;

namespace
{
    // 窗口与登录页共用的书本图标。
    QPixmap book()
    {
        QPixmap image(128, 128);
        image.fill(Qt::transparent);
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#28645d"));
        p.drawRoundedRect(0, 0, 128, 128, 32, 32);
        p.setBrush(QColor("#e8faf0"));
        p.drawPolygon(QPolygonF{{22,36},{59,45},{59,99},{22,89}});
        p.setBrush(QColor("#c2e890"));
        p.drawPolygon(QPolygonF{{69,45},{106,36},{106,89},{69,99}});
        return image;
    }

    QString roleName(char role)
    {
        if (role == 's') return "学生";
        if (role == 't') return "老师";
        return "管理员";
    }
}

Window::Window(StudentManger& manager) : manager(manager)
{
    setWindowTitle("学录  ·  学生成绩管理系统");
    setWindowIcon(QIcon(book()));
    resize(1050, 710);
    setMinimumSize(900, 595);
    setStyleSheet(R"(
        QMainWindow, QDialog { background:#f3f6f5; }
        QWidget { color:#1b3434; font-size:14px; }
        QFrame#card { background:white; border:1px solid #dde7e3; border-radius:16px; }
        QFrame#side { background:#153e3b; border-radius:15px; }
        QLabel { background:transparent; }
        QLabel#title { font-size:25px; font-weight:700; }
        QLabel#brand { font-size:24px; font-weight:bold; color:#f5fff7; }
        QLabel#heading { font-size:17px; font-weight:600; }
        QLabel#hint { color:#627975; font-size:13px; }
        QLabel#light { color:#c4dcd4; }
        QLabel#eyebrow { font-weight:bold; color:#287166; }
        QPushButton { border:1px solid #d2dfdc; border-radius:7px; padding:8px 13px;
                      background:white; font-weight:500; min-height:19px; }
        QPushButton:hover { background:#e9f3ee; border-color:#96b8ab; }
        QPushButton#primary { color:white; background:#1d695e; border-color:#1d695e; }
        QPushButton#primary:hover { background:#11554b; }
        QPushButton#danger { color:#ac443b; }
        QPushButton#nav, QPushButton#active { text-align:left; background:transparent;
                      color:#e0ede8; border:0; padding:13px 16px; }
        QPushButton#nav:hover { background:#27514e; }
        QPushButton#active { background:#ceecac; color:#143832; font-weight:bold; }
        QLineEdit,QComboBox,QDoubleSpinBox { background:white; border:1px solid #cedbd8;
                      border-radius:7px; padding:8px 10px; min-height:21px; }
        QLineEdit:focus,QComboBox:focus,QDoubleSpinBox:focus { border:1px solid #268272; }
        QTableWidget { background:white; alternate-background-color:#f6f9f8;
                      border:1px solid #e2eae7; border-radius:6px; outline:none;
                      selection-background-color:#d9ede5; selection-color:#123a33; }
        QHeaderView::section { background:#edf3f1; color:#48645f; font-weight:600;
                      padding:10px 3px; border:0; }
        QComboBox QAbstractItemView { background:white; selection-background-color:#dbeee7; }
        QRadioButton { spacing:7px; }
    )");
    showLogin();
}

QLabel* Window::label(const QString& text, const QString& style)
{
    auto item = new QLabel(text);
    item->setTextFormat(Qt::PlainText);
    item->setObjectName(style);
    return item;
}

QLineEdit* Window::input(const QString& hint, bool secret)
{
    auto field = new QLineEdit;
    field->setPlaceholderText(hint);
    field->setMaxLength(128);
    if (secret) field->setEchoMode(QLineEdit::Password);
    return field;
}

QPushButton* Window::button(const QString& text, function<void()> action, const QString& style)
{
    auto b = new QPushButton(text);
    b->setObjectName(style);
    b->setCursor(Qt::PointingHandCursor);
    connect(b, &QPushButton::clicked, this, [action]()
    {
        try { action(); }
        catch (const QString& error)
        {
            QMessageBox::warning(QApplication::activeWindow(), "操作提示", error.toHtmlEscaped());
        }
    });
    return b;
}

bool Window::confirm(const QString& message)
{
    QMessageBox box(QMessageBox::Question, "确认操作", "", QMessageBox::NoButton, this);
    box.setTextFormat(Qt::PlainText);
    box.setText(message);
    auto ok = box.addButton("确定", QMessageBox::AcceptRole);
    auto cancel = box.addButton("取消", QMessageBox::RejectRole);
    box.setDefaultButton(cancel);
    box.exec();
    return box.clickedButton() == ok;
}

void Window::submit(QDialog& box, QVBoxLayout* layout, function<void()> action, const QString& text)
{
    box.setMinimumWidth(415);
    layout->setSpacing(12);
    layout->setContentsMargins(26,24,26,24);
    auto row = new QHBoxLayout;
    row->addStretch();
    row->addWidget(button("取消", [&box]{ box.reject(); }));
    auto ok = button(text, [&box, action]{ action(); box.accept(); }, "primary");
    ok->setDefault(true);
    row->addWidget(ok);
    layout->addLayout(row);
}

void Window::showLogin()
{
    manager.logout();
    user = {};
    people.clear();
    subjects.clear();
    records.clear();
    auto root = new QWidget;
    auto outer = new QHBoxLayout(root);
    outer->addStretch();
    auto card = new QFrame;
    card->setObjectName("card");
    card->setFixedSize(435, 476);
    outer->addWidget(card, 0, Qt::AlignCenter);
    outer->addStretch();
    auto form = new QVBoxLayout(card);
    form->setContentsMargins(43, 36, 43, 35);
    form->setSpacing(12);
    auto logo = label("");
    logo->setPixmap(book().scaled(50,50,Qt::KeepAspectRatio,Qt::SmoothTransformation));
    form->addWidget(logo, 0, Qt::AlignLeft);
    form->addWidget(label("学录  ·  成绩管理系统", "title"));
    form->addWidget(label("选择身份，登录你的账号", "hint"));
    form->addSpacing(12);
    auto roles = new QButtonGroup(card);
    auto row = new QHBoxLayout;
    for (char role : {'s','t','a'})
    {
        auto option = new QRadioButton(roleName(role));
        roles->addButton(option, role);
        row->addWidget(option);
    }
    roles->button('s')->setChecked(true);
    form->addLayout(row);
    auto id = input("学号"), password = input("密码", true);
    form->addWidget(id);
    form->addWidget(password);
    auto login = button("登  录", [=]
    {
        user = manager.login(roles->checkedId(), id->text(), password->text());
        openPage(user.Role == 's' ? "个人成绩" : user.Role == 't' ? "成绩管理" : "老师账号");
    }, "primary");
    form->addWidget(login);
    auto activate = button("首次使用  ·  注册激活", [=]{ showRegister(roles->checkedId()); });
    auto policy = activate->sizePolicy();
    policy.setRetainSizeWhenHidden(true);
    activate->setSizePolicy(policy);
    form->addWidget(activate);
    connect(roles, &QButtonGroup::idClicked, card, [=](int role)
    {
        id->clear();
        password->clear();
        id->setPlaceholderText(role == 's' ? "学号" : role == 't' ? "工号" : "管理员账号");
        activate->setVisible(role != 'a');
        id->setFocus();
    });
    connect(id, &QLineEdit::returnPressed, password, [=]{ password->setFocus(); });
    connect(password, &QLineEdit::returnPressed, login, &QPushButton::click);
    setCentralWidget(root);
    id->setFocus();
}

void Window::showRegister(char role)
{
    QDialog box(this);
    box.setWindowTitle(roleName(role) + "注册");
    auto form = new QVBoxLayout(&box);
    form->addWidget(label(roleName(role) + "账号激活", "heading"));
    form->addWidget(label(role == 's' ? "请向老师或管理员领取激活码。" : "请向管理员领取激活码。", "hint"));
    auto id = input(role == 's' ? "学号" : "工号"), code = input("一次性激活码");
    auto pass = input("设置密码（8～128 位）", true), again = input("确认密码", true);
    for (auto field : {id,code,pass,again}) form->addWidget(field);
    submit(box, form, [=]
    {
        if (pass->text() != again->text()) throw QString("两次密码不一致。");
        manager.registerAccount(role, id->text(), code->text(), pass->text());
    }, "激活账号");
    if (box.exec()) QMessageBox::information(this, "注册成功", "账号已激活，请使用新密码登录。");
}

void Window::openPage(QString page)
{
    user = manager.personal();
    pageName = page;
    auto root = new QWidget;
    auto layout = new QHBoxLayout(root);
    layout->setSpacing(17);
    layout->setContentsMargins(18,18,18,18);
    auto side = new QFrame;
    side->setFixedWidth(190);
    side->setObjectName("side");
    layout->addWidget(side);
    auto nav = new QVBoxLayout(side);
    nav->setContentsMargins(16,27,16,18);
    nav->setSpacing(8);
    nav->addWidget(label("  学录", "brand"));
    nav->addWidget(label("    " + roleName(user.Role) + "工作台", "light"));
    nav->addSpacing(26);
    QStringList pages;
    if (user.Role == 's') pages = {"个人成绩","个人信息"};
    if (user.Role == 't') pages = {"成绩管理","科目管理","学生账号"};
    if (user.Role == 'a') pages = {"老师账号","学生账号"};
    pages << "个人账号";
    for (const auto& name : pages)
        nav->addWidget(button(name, [this,name]{ openPage(name); }, name == page ? "active" : "nav"));
    nav->addStretch();
    auto identity = label("   " + user.name, "light");
    identity->setToolTip(user.name);
    identity->setText(identity->fontMetrics().elidedText(identity->text(), Qt::ElideRight, 152));
    nav->addWidget(identity);
    nav->addWidget(button("退出登录", [this]{ showLogin(); }, "nav"));
    auto content = new QFrame;
    content->setObjectName("card");
    layout->addWidget(content, 1);
    body = new QVBoxLayout(content);
    body->setSpacing(15);
    body->setContentsMargins(26,25,26,23);
    body->addWidget(label(page, "title"));
    tools = new QHBoxLayout;
    body->addLayout(tools);
    setCentralWidget(root);
    if (page == "个人信息") personalPage();
    else if (page == "个人账号") passwordPage();
    else if (page == "老师账号" || page == "学生账号") accountPage(page == "学生账号" ? 's' : 't');
    else if (page == "科目管理") coursePage();
    else scorePage();
}

void Window::makeTable(const QStringList& headers, const QString& hint)
{
    search = input(hint);
    search->setClearButtonEnabled(true);
    tools->addWidget(search,1);
    tools->addWidget(button("刷新", [this]{ refresh(); }));
    table = new QTableWidget(0, headers.size());
    table->setHorizontalHeaderLabels(headers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    table->setShowGrid(false);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(41);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->horizontalHeader()->setMinimumSectionSize(80);
    body->addWidget(table,1);
    count = label("", "hint");
    body->addWidget(count);
    connect(search, &QLineEdit::textChanged, table, [this]{ filter(); });
}

void Window::addRow(const QStringList& cells)
{
    int row = table->rowCount();
    table->insertRow(row);
    for (int col = 0; col < cells.size(); ++col)
    {
        auto item = new QTableWidgetItem(cells[col]);
        item->setTextAlignment(Qt::AlignCenter);
        item->setToolTip(cells[col]);
        table->setItem(row, col, item);
    }
}

void Window::filter()
{
    table->clearSelection();
    int total = 0;
    for (int row = 0; row < table->rowCount(); ++row)
    {
        bool visible = false;
        for (int col = 0; col < table->columnCount(); ++col)
            if (table->item(row,col)->text().contains(search->text().trimmed(), Qt::CaseInsensitive))
                visible = true;
        table->setRowHidden(row,!visible);
        if (visible) ++total;
    }
    count->setText(total ? QString("共 %1 条记录").arg(total) :
                   search->text().isEmpty() ? "暂无记录" : "没有匹配的记录，请尝试其他关键词。");
}

int Window::selected()
{
    int row = table->currentRow();
    if (row < 0 || table->isRowHidden(row) || !table->selectionModel()->isRowSelected(row))
        throw QString("请先选中一条记录。");
    return row;
}

void Window::refresh()
{
    QString keyword = search->text();
    openPage(pageName);
    search->setText(keyword);
}
