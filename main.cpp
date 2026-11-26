#include "database.h"
#include "login.h"
#include "mainwindow.h"

#include <QApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QMessageBox>
#include <QTranslator>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QCoreApplication::setOrganizationName(QStringLiteral("Dgut"));
    QCoreApplication::setApplicationName(QStringLiteral("HospitalSystem"));

    // 让对话框上的“确定/取消”等标准按钮显示中文
    QTranslator qtTranslator;
    if (qtTranslator.load(QLocale(QLocale::Chinese, QLocale::China), QStringLiteral("qtbase"),
                          QStringLiteral("_"), QLibraryInfo::path(QLibraryInfo::TranslationsPath))) {
        app.installTranslator(&qtTranslator);
    }

    // 先连数据库：连不上就没必要继续，直接给出明确提示
    QString error;
    if (!Database::instance().openFromConfig(&error)) {
        QMessageBox::critical(nullptr, QObject::tr("数据库连接失败"),
                              QObject::tr("程序启动时无法打开数据库。\n\n%1").arg(error));
        return 1;
    }

    LoginDialog login;
    if (login.exec() != QDialog::Accepted) {
        Database::instance().close();
        return 0;
    }

    int code = 0;
    {
        // 用作用域保证窗口（以及它持有的模型）先析构，再关闭数据库连接
        MainWindow window(login.userId(), login.userName(), login.fullName());
        window.show();
        code = app.exec();
    }

    Database::instance().close();
    return code;
}
