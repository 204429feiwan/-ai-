#include <QApplication>
#include <QFont>
#include <QMessageBox>
#include <QSslSocket>

#include "mainwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("实验报告评语生成工具"));
    app.setOrganizationName(QStringLiteral("SCJDesign"));

    QFont font = app.font();
    font.setFamily(QStringLiteral("Microsoft YaHei UI"));
    font.setPointSize(10);  
    app.setFont(font);

    MainWindow window;
    window.show();

    if (!QSslSocket::supportsSsl()) {
        QMessageBox::warning(
            &window,
            QStringLiteral("TLS 未就绪"),
            QStringLiteral(
                "当前程序未加载 TLS 插件，HTTPS 请求将失败。\n\n"
                "解决方法：\n"
                "1. 在 CLion 中重新 Build 项目（会自动复制 TLS 插件）\n"
                "2. 确认 exe 同目录存在 plugins/tls/qschannelbackend.dll\n"
                "3. 或手动运行 windeployqt 部署 Qt 依赖"));
    }

    return QApplication::exec();
}
