#include "Window.h"
#include <cmath>

namespace
{
    QString decimal(double value)
    {
        return QString::number(value,'f',2);
    }

    class Chart : public QWidget
    {
        public:
            enum Kind { Bars, Ring, Line };
            explicit Chart(Kind kind, bool expanded = false) : kind(kind), expanded(expanded)
            {
                if (!expanded)
                {
                    setMinimumSize(184,165);
                    setMaximumHeight(195);
                    setCursor(Qt::PointingHandCursor);
                    setToolTip("点击查看大图和完整数据");
                }
            }

            void setData(const Statistics& data, bool byAverage, QString title)
            {
                stats = data;
                average = byAverage;
                heading = title;
                if (expanded) setMinimumSize(510, kind == Bars ? qMax(220, 60 + 44 * int(stats.means.size())) : 240);
                update();
            }

        private:
            Kind kind;
            bool expanded;
            Statistics stats;
            bool average = false;
            QString heading;

            void paintEvent(QPaintEvent*) override
            {
                QPainter p(this);
                p.setRenderHint(QPainter::Antialiasing);
                if (!expanded)
                {
                    compactChart(p);
                    return;
                }
                p.fillRect(rect(), Qt::white);
                p.setPen(QColor("#193d38"));
                p.drawText(20,28,heading);
                if (kind == Bars ? stats.means.isEmpty() : !stats.count)
                {
                    p.drawText(rect(), Qt::AlignCenter, "当前范围暂无成绩");
                    return;
                }
                if (kind == Bars) bars(p);
                if (kind == Ring) ring(p);
                if (kind == Line) line(p);
            }

            void compactChart(QPainter& p)
            {
                p.setPen(QColor("#d9e6e1"));
                p.setBrush(Qt::white);
                p.drawRoundedRect(rect().adjusted(0,0,-1,-1),10,10);
                QFont font = p.font();
                font.setPixelSize(14);
                font.setBold(true);
                p.setFont(font);
                p.setPen(QColor("#183f39"));
                p.drawText(13,24,heading);
                font.setBold(false);
                font.setPixelSize(12);
                p.setFont(font);
                p.setPen(QColor("#397367"));
                p.drawText(width()-39,24,"放大");
                if (!stats.count)
                {
                    p.drawText(rect(),Qt::AlignCenter,"暂无成绩");
                    return;
                }
                if (kind==Bars)
                {
                    int n = qMin(4,int(stats.means.size()));
                    int gap = qMin(36,(height()-42)/qMax(1,n));
                    for (int i=0; i<n; ++i)
                    {
                        auto item = stats.means[i];
                        int y = 38 + i*gap;
                        p.setPen(QColor("#34554e"));
                        QString name = item.first.section("  ",1);
                        p.drawText(13,y+10,p.fontMetrics().elidedText(name,Qt::ElideRight,width()-79));
                        p.drawText(width()-61,y-4,48,18,Qt::AlignRight|Qt::AlignVCenter,decimal(item.second));
                        p.setPen(Qt::NoPen);
                        p.setBrush(QColor("#eaf2ef"));
                        p.drawRoundedRect(QRectF(13,y+15,width()-26,6),3,3);
                        p.setBrush(QColor("#278474"));
                        p.drawRoundedRect(QRectF(13,y+15,(width()-26)*item.second/100,6),3,3);
                    }
                    return;
                }
                if (kind==Ring)
                {
                    const QStringList labels = {"优秀","良好","中等","及格","不及格"};
                    const QStringList colors = {"#197567","#64b19f","#5d8dc9","#ecb253","#d7685a"};
                    int d = qMin(width()-114,height()-55);
                    int cy = (height()+30)/2;
                    QRectF circle(10,cy-d/2,d,d);
                    int start = 1440, seen = 0;
                    for (int i=0; i<5; ++i)
                    {
                        seen += stats.levels[i];
                        int end = 1440 - qRound(5760.0*seen/stats.count);
                        p.setPen(Qt::NoPen);
                        p.setBrush(QColor(colors[i]));
                        if (start!=end) p.drawPie(circle,start,end-start);
                        start = end;
                        int x = width()-95, y = cy + (i-2)*23;
                        p.drawEllipse(QPoint(x,y),4,4);
                        p.setPen(QColor("#34554e"));
                        p.drawText(x+9,y+4,labels[i]);
                        p.drawText(width()-50,y-10,40,20,Qt::AlignRight|Qt::AlignVCenter,
                                   QString::number(100.0*stats.levels[i]/stats.count,'f',0)+"%");
                    }
                    p.setPen(Qt::NoPen);
                    p.setBrush(Qt::white);
                    p.drawEllipse(circle.adjusted(d*.19,d*.19,-d*.19,-d*.19));
                    p.setPen(QColor("#204e45"));
                    p.drawText(circle,Qt::AlignCenter,QString::number(stats.count)+" 条");
                    return;
                }
                line(p);
            }

            void mousePressEvent(QMouseEvent* event) override
            {
                if (expanded || event->button()!=Qt::LeftButton) return;
                QDialog box(this);
                box.resize(780,500);
                QString title = kind==Bars && stats.means.size()>4 ? "全部科目均分" : heading;
                box.setWindowTitle(title);
                auto layout = new QVBoxLayout(&box);
                auto scroll = new QScrollArea;
                auto large = new Chart(kind,true);
                large->setData(stats,average,title);
                scroll->setWidgetResizable(true);
                scroll->setFrameShape(QFrame::NoFrame);
                scroll->setWidget(large);
                layout->addWidget(scroll);
                box.exec();
            }

            void bars(QPainter& p)
            {
                int left = qMin(205,width()/3), span = width() - left - 80;
                for (int i = 0; i < stats.means.size(); ++i)
                {
                    const auto& item = stats.means[i];
                    int y = 62 + 44*i;
                    p.setPen(QColor("#374d4b"));
                    p.drawText(18,y+5,p.fontMetrics().elidedText(item.first,Qt::ElideRight,left-30));
                    p.setPen(Qt::NoPen);
                    p.setBrush(QColor("#edf3f1"));
                    p.drawRoundedRect(QRectF(left,y-9,span,18),5,5);
                    p.setBrush(QColor("#258173"));
                    p.drawRoundedRect(QRectF(left,y-9,span*item.second/100,18),5,5);
                    p.setPen(QColor("#18483f"));
                    p.drawText(width()-68,y+5,decimal(item.second));
                }
            }

            void ring(QPainter& p)
            {
                const QStringList labels = {"优秀","良好","中等","及格","不及格"};
                const QStringList colors = {"#197567","#64b19f","#5d8dc9","#ecb253","#d7685a"};
                int size = std::min({width()/2-42,height()-70,285});
                int cy = (height()+32)/2, x = width()/2+24;
                QRectF circle((width()/2-size)/2,cy-size/2,size,size);
                int start = 90*16, seen = 0;
                for (int i = 0; i < 5; ++i)
                {
                    seen += stats.levels[i];
                    int end = 90*16 - qRound(360.0*16*seen/stats.count);
                    p.setPen(Qt::NoPen);
                    p.setBrush(QColor(colors[i]));
                    if (end != start) p.drawPie(circle,start,end-start);
                    start = end;
                    int y = cy-68 + i*34;
                    p.drawRoundedRect(x,y-6,12,12,3,3);
                    p.setPen(QColor("#264641"));
                    p.drawText(x+24,y+5,labels[i]);
                    p.drawText(x+90,y+5,QString::number(stats.levels[i])+" 条");
                    p.drawText(x+155,y+5,QString::number(100.0*stats.levels[i]/stats.count,'f',1)+"%");
                }
                p.setPen(Qt::NoPen);
                p.setBrush(Qt::white);
                p.drawEllipse(circle.adjusted(size*.22,size*.22,-size*.22,-size*.22));
                p.setPen(QColor("#19493f"));
                p.drawText(circle,Qt::AlignCenter,QString("%1 条").arg(stats.count));
            }

            void line(QPainter& p)
            {
                const auto& rows = stats.rows;
                double maxScore = rows.front().metric(average)/100.0;
                double ceiling = qMax(100.0, std::ceil(maxScore/100)*100);
                const int left = expanded ? 74 : 39, top = expanded ? 55 : 45;
                const int bottom = height()-(expanded ? 48 : 35), right = width()-(expanded ? 36 : 26);
                int steps = expanded ? 4 : 2;
                for (int i = 0; i <= steps; ++i)
                {
                    int y = bottom-(bottom-top)*i/steps;
                    p.setPen(QColor("#dde8e5"));
                    p.drawLine(left,y,right,y);
                    p.setPen(QColor("#60736f"));
                    p.drawText(0,y-12,left-7,24,Qt::AlignRight|Qt::AlignVCenter,QString::number(ceiling*i/steps));
                }
                QPolygonF points;
                int last = rows.back().rank;
                for (const auto& row : rows)
                {
                    double x = last == 1 ? (left+right)*.5 : left + (right-left)*double(row.rank-1)/(last-1);
                    double y = bottom - (bottom-top)*row.metric(average)/(100.0*ceiling);
                    QPointF pt(x,y);
                    if (points.isEmpty() || points.last()!=pt) points << pt;
                }
                QPolygonF area = points;
                area << QPointF(points.last().x(),bottom) << QPointF(points.first().x(),bottom);
                QLinearGradient fade(0,top,0,bottom);
                fade.setColorAt(0,QColor(57,157,137,65));
                fade.setColorAt(1,QColor(57,157,137,4));
                p.setPen(Qt::NoPen);
                p.setBrush(fade);
                p.drawPolygon(area);
                p.setPen(QPen(QColor("#20776a"),2.5));
                p.drawPolyline(points);
                p.setBrush(QColor("#20776a"));
                if (points.size() < 50)
                    for (const auto& point : points) p.drawEllipse(point,3.5,3.5);
                p.setPen(QColor("#53746b"));
                int ticks = qMin(expanded ? 6 : (width()<221 ? 2 : 3),last);
                for (int i = 0; i < ticks; ++i)
                {
                    int rank = ticks == 1 ? 1 : 1 + qRound(i*double(last-1)/(ticks-1));
                    int x = last == 1 ? (left+right)/2 : left + qRound((right-left)*double(rank-1)/(last-1));
                    p.drawText(x-36,bottom+5,72,24,Qt::AlignCenter,QString("第%1名").arg(rank));
                }
            }
    };

    QTableWidget* readOnlyTable(QStringList titles)
    {
        auto view = new QTableWidget(0,titles.size());
        view->setHorizontalHeaderLabels(titles);
        view->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        view->verticalHeader()->hide();
        view->verticalHeader()->setDefaultSectionSize(38);
        view->setEditTriggers(QAbstractItemView::NoEditTriggers);
        view->setSelectionBehavior(QAbstractItemView::SelectRows);
        view->setSelectionMode(QAbstractItemView::SingleSelection);
        view->setAlternatingRowColors(true);
        view->setShowGrid(false);
        return view;
    }
}

void Window::analysisPage()
{
    body->setSpacing(10);
    body->setContentsMargins(22,18,22,16);
    auto clas = new QComboBox;
    auto course = new QComboBox;
    auto mode = new QComboBox;
    clas->addItem("全部班级",QString(""));
    QStringList classes;
    for (const auto& a : manager.accounts('s')) classes << a.clas;
    classes.removeDuplicates();
    classes.sort();
    for (const auto& name : classes) clas->addItem(name,name);
    course->addItem("全部科目",0);
    for (const auto& c : manager.courses()) course->addItem(c.id+"  "+c.name,c.number);
    for (auto menu : {clas,course})
    {
        menu->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        menu->setMinimumContentsLength(7);
    }
    mode->addItems({"总分排名","平均分排名"});
    tools->addWidget(clas,2);
    tools->addWidget(course,3);
    tools->addWidget(mode,2);
    auto summary = new QHBoxLayout;
    QList<QLabel*> values;
    for (const auto& title : {"学生人数","成绩条数","平均分","最高分","最低分","及格率"})
    {
        auto card = new QFrame;
        card->setStyleSheet("QFrame {background:#edf5f1;border-radius:7px;}");
        auto layout = new QVBoxLayout(card);
        layout->addWidget(label(title,"hint"));
        auto value = label("—","heading");
        values << value;
        layout->addWidget(value);
        summary->addWidget(card,1);
    }
    body->addLayout(summary);
    auto charts = new QHBoxLayout;
    auto bars = new Chart(Chart::Bars);
    auto ring = new Chart(Chart::Ring);
    auto line = new Chart(Chart::Line);
    bars->setObjectName("subjectMeans");
    ring->setObjectName("gradeDistribution");
    line->setObjectName("rankCurve");
    for (auto chart : {bars,ring,line}) charts->addWidget(chart,1);
    body->addLayout(charts);
    auto ranks = readOnlyTable({"名次","学号","姓名","班级","科目数","总分","平均分"});
    body->addWidget(ranks,1);
    auto note = label("","hint");
    note->setWordWrap(true);
    body->addWidget(note);

    auto updateData = [=]
    {
        bool single = course->currentIndex() > 0;
        bool mean = !single && mode->currentIndex()==1;
        Statistics data;
        try { data = manager.statistics(clas->currentData().toString(),course->currentData().toLongLong(),mean); }
        catch (const QString& message)
        {
            QMessageBox::warning(this,"无法读取统计",message);
            showLogin();
            return;
        }
        bool allowAverage = !single && data.differentCounts;
        mode->setVisible(allowAverage);
        if (!allowAverage)
        {
            QSignalBlocker blocker(mode);
            mode->setCurrentIndex(0);
            mean = false;
        }
        QStringList text = {QString::number(data.rows.size()),QString::number(data.count),
                            data.count ? decimal(data.mean) : "—", data.count ? decimal(data.high) : "—",
                            data.count ? decimal(data.low) : "—",
                            data.count ? QString::number(100.0*data.passed/data.count,'f',1)+"%" : "—"};
        for (int i = 0; i < values.size(); ++i) values[i]->setText(text[i]);
        ranks->setRowCount(0);
        ranks->setColumnHidden(4,single);
        ranks->setColumnHidden(6,single);
        ranks->horizontalHeaderItem(5)->setText(single ? "单科成绩" : "总分");
        for (const auto& r : data.rows)
        {
            int index = ranks->rowCount();
            ranks->insertRow(index);
            QStringList row = {QString::number(r.rank),r.id,r.name,r.clas,QString::number(r.count),
                               decimal(r.total/100.0),decimal(r.metric(true)/100.0)};
            for (int j = 0; j < row.size(); ++j)
            {
                auto cell = new QTableWidgetItem(row[j]);
                cell->setTextAlignment(Qt::AlignCenter);
                cell->setToolTip(row[j]);
                if (j == 0 || j == (mean ? 6 : 5)) cell->setForeground(QColor("#157268"));
                ranks->setItem(index,j,cell);
            }
        }
        bars->setData(data,mean,single ? "单科均分" : data.means.size()>4 ? "各科均分（前 4 科）" : "各科均分");
        ring->setData(data,mean,"等级分布");
        line->setData(data,mean,single ? "单科排名曲线" : mean ? "平均分排名曲线" : "总分排名曲线");
        if (!data.count) note->setText("当前筛选范围暂无成绩，请更换班级或科目。");
        else if (single) note->setText("按单科成绩排名，同分并列。点击图表可放大。");
        else if (allowAverage) note->setText("已录入的科目数不同，可切换总分或平均分排名。未录入不计零分，同分并列。");
        else note->setText("每人均已录入 " + QString::number(data.rows.front().count) + " 科，按总分排名，同分并列。平均分保留两位小数。");
    };
    for (auto menu : {clas,course,mode}) connect(menu,&QComboBox::currentIndexChanged,ranks,updateData);
    tools->addWidget(button("刷新",updateData));
    updateData();
}

void Window::historyPage()
{
    bool teacher = user.Role == 't';
    auto key = input("搜索操作人、学号、科目或操作类型");
    key->setClearButtonEnabled(true);
    auto days = new QComboBox;
    days->addItem("全部时间",0);
    days->addItem("今天",1);
    days->addItem("近 7 天",7);
    days->addItem("近 30 天",30);
    tools->addWidget(key,1);
    tools->addWidget(days);
    QStringList titles = {"时间","操作人","操作类型","操作对象与详情"};
    if (teacher) titles << "成绩变化";
    auto log = readOnlyTable(titles);
    log->horizontalHeader()->setSectionResizeMode(0,QHeaderView::Fixed);
    log->setColumnWidth(0,168);
    log->horizontalHeader()->setSectionResizeMode(2,QHeaderView::Fixed);
    log->setColumnWidth(2,110);
    body->addWidget(log,1);
    auto detail = label("","hint");
    detail->setWordWrap(true);
    detail->setTextInteractionFlags(Qt::TextSelectableByMouse);
    body->addWidget(detail);
    auto reload = [=]
    {
        log->setRowCount(0);
        detail->clear();
        auto rows = manager.history(key->text(),days->currentData().toInt());
        log->setRowCount(rows.size());
        for (int i = 0; i < rows.size(); ++i)
            for (int j = 0; j < titles.size(); ++j)
            {
                auto cell = new QTableWidgetItem(rows[i][j]);
                cell->setToolTip(rows[i][j]);
                cell->setTextAlignment(Qt::AlignCenter);
                log->setItem(i,j,cell);
            }
        detail->setText(QString("共 %1 条记录，按最近操作排列。选中一行查看完整详情。").arg(rows.size()));
    };
    auto query = button("查询 / 刷新",reload,"primary");
    tools->addWidget(query);
    connect(key,&QLineEdit::returnPressed,query,&QPushButton::click);
    connect(days,&QComboBox::currentIndexChanged,query,&QPushButton::click);
    connect(log,&QTableWidget::itemSelectionChanged,detail,[=]
    {
        QStringList row;
        for (auto item : log->selectedItems()) row << item->text();
        if (!row.isEmpty()) detail->setText(row.join("   ·   "));
    });
    reload();
}
