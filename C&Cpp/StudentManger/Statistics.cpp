#include "StudentManger.h"
#include <QMap>
#include <algorithm>

Statistics StudentManger::statistics(const QString& clas, qint64 course, bool byAverage)
{
    check("t");
    Statistics result;
    QMap<qint64,RankRow> students;
    QMap<QString,QPair<double,int>> subjects;
    for (const auto& s : scores())
    {
        if (!clas.isEmpty() && clas != s.clas) continue;
        if (course && course != s.course) continue;
        auto& subject = subjects[s.courseId + "  " + s.subject];
        subject.first += s.score;
        ++subject.second;

        auto& row = students[s.student];
        row.id = s.id;
        row.name = s.name;
        row.clas = s.clas;
        ++row.count;
        row.total += qRound64(s.score * 100);
        if (!result.count || s.score < result.low) result.low = s.score;
        result.high = qMax(s.score,result.high);
        result.mean += s.score;
        ++result.count;
        if (s.score >= 60) ++result.passed;
        int group = s.score >= 90 ? 0 : s.score >= 80 ? 1 : s.score >= 70 ? 2 : s.score >= 60 ? 3 : 4;
        ++result.levels[group];
    }
    if (result.count) result.mean /= result.count;
    for (auto it = subjects.cbegin(); it != subjects.cend(); ++it)
        result.means.append({it.key(), it.value().first / it.value().second});

    result.rows = students.values();
    for (const auto& row : result.rows)
        if (row.count != result.rows.front().count) result.differentCounts = true;
    // 同科目数下直接按总分排序，避免均分四舍五入产生额外并列。
    byAverage = byAverage && result.differentCounts;
    std::sort(result.rows.begin(),result.rows.end(),[byAverage](const RankRow& a, const RankRow& b)
    {
        if (a.metric(byAverage) != b.metric(byAverage)) return a.metric(byAverage) > b.metric(byAverage);
        return a.id < b.id;
    });
    for (int i = 0; i < result.rows.size(); ++i)
    {
        auto& row = result.rows[i];
        if (i && row.metric(byAverage) == result.rows[i-1].metric(byAverage))
            row.rank = result.rows[i-1].rank;
        else row.rank = i + 1;
    }
    return result;
}
