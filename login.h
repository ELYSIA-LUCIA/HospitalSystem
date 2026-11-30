#ifndef LOGIN_H
#define LOGIN_H

#include <QDialog>

QT_BEGIN_NAMESPACE
class QLabel;
namespace Ui {
class LoginDialog;
}
QT_END_NAMESPACE

/*!
 * \brief 登录对话框
 *
 * 校验通过后调用 accept()，主程序再从 userId()/fullName() 取当前用户，
 * 用于状态栏显示和操作记录的 USER_ID 字段。
 */
class LoginDialog : public QDialog
{
    Q_OBJECT

public:
    explicit LoginDialog(QWidget *parent = nullptr);
    ~LoginDialog() override;

    QString userId() const;
    QString userName() const;
    QString fullName() const;

private slots:
    void tryLogin();
    void openRegister();

private:
    void showHint(const QString &text, bool error);

    Ui::LoginDialog *ui;
    QLabel *m_hintLabel = nullptr;
    QString m_userId;
    QString m_userName;
    QString m_fullName;
    int m_failedAttempts = 0;
};

#endif // LOGIN_H
