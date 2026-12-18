#pragma once
#include <QString>
#include <QList>
#include <array>

struct RankRow
{
    QString id, name, clas;
    int rank = 0, count = 0;
    qint64 total = 0;   // 以百分之一分保存，避免浮点累加影响并列名次。

    double average() const { return count ? total / (100.0 * count) : 0; }
    qint64 metric(bool byAverage) const
    {
        return byAverage && count ? (total + count / 2) / count : total;
    }
};

struct Statistics
{
    QList<RankRow> rows;
    QList<QPair<QString,double>> means;
    std::array<int,5> levels{};
    int count = 0, passed = 0;
    bool differentCounts = false;
    double mean = 0, high = 0, low = 0;
};
