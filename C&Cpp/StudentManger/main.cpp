#include "Window.h"

void prepareDemo(StudentManger& manager);

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("StudentManger");
    app.setStyle("Fusion");
    app.setFont(QFont("Microsoft YaHei UI", 10));

    try
    {
        bool demo = app.arguments().contains("--demo");
        QString file = ":memory:";
        if (!demo)
        {
            QString path = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
            if (!QDir().mkpath(path)) throw QString("无法创建数据目录：" + path);
            file = path + "/grades.db";
        }
        StudentManger manager(file);
        if (demo) prepareDemo(manager);
        Window window(manager);
        if (demo) window.setWindowTitle("【验收演示 · 关闭后重置】" + window.windowTitle());
        window.show();
        return app.exec();
    }
    catch (const QString& error)
    {
        QMessageBox::critical(nullptr, "启动失败", error);
        return 1;
    }
}
