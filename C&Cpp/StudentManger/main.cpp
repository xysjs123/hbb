#include "Window.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName("StudentManger");
    app.setStyle("Fusion");
    app.setFont(QFont("Microsoft YaHei UI", 10));

    try
    {
        QString path = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        if (!QDir().mkpath(path)) throw QString("无法创建数据目录：" + path);
        StudentManger manager(path + "/grades.db");
        Window window(manager);
        window.show();
        return app.exec();
    }
    catch (const QString& error)
    {
        QMessageBox::critical(nullptr, "启动失败", error);
        return 1;
    }
}
