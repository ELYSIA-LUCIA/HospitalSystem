#include "login.h"
#include "ui_login.h"

#include "database.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlError>
#include <QSqlQuery>
#include <QVBoxLayout>

namespace {

//! 注册对话框：直接在代码里搭界面，不单独占一个 .ui 文件
class RegisterDialog : public QDialog
{
public:
    explicit RegisterDialog(QWidget *parent = nullptr)
        : QDialog(parent)
    {
        setWindowTitle(tr("注册新用户"));
        setMinimumWidth(360);

        m_fullName = new QLineEdit(this);
        m_userName = new QLineEdit(this);
        m_password = new QLineEdit(this);
        m_password->setEchoMode(QLineEdit::Password);
        m_confirm = new QLineEdit(this);
        m_confirm->setEchoMode(QLineEdit::Password);

        m_fullName->setPlaceholderText(tr("例如：张三"));
        m_userName->setPlaceholderText(tr("登录时使用，不能重复"));
        m_password->setPlaceholderText(tr("至少 6 位"));
        m_confirm->setPlaceholderText(tr("再输入一次密码"));

        auto *form = new QFormLayout;
        form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
        form->addRow(tr("姓　　名："), m_fullName);
        form->addRow(tr("用 户 名："), m_userName);
        form->addRow(tr("密　　码："), m_password);
        form->addRow(tr("确认密码："), m_confirm);

        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        if (QPushButton *ok = buttons->button(QDialogButtonBox::Ok))
            ok->setText(tr("注册"));
        if (QPushButton *cancel = buttons->button(QDialogButtonBox::Cancel))
            cancel->setText(tr("取消"));

        auto *layout = new QVBoxLayout(this);
        layout->addLayout(form);
        layout->addWidget(buttons);

        connect(buttons, &QDialogButtonBox::accepted, this, &RegisterDialog::save);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    }

    QString userName() const { return m_userName->text().trimmed(); }

private:
    void save()
    {
        const QString fullName = m_fullName->text().trimmed();
        const QString userName = m_userName->text().trimmed();
        const QString password = m_password->text();
        const QString confirm = m_confirm->text();

        if (fullName.isEmpty() || userName.isEmpty() || password.isEmpty()) {
            QMessageBox::warning(this, tr("注册"), tr("姓名、用户名和密码都不能为空。"));
            return;
        }
        if (password.size() < 6) {
            QMessageBox::warning(this, tr("注册"), tr("密码长度不能少于 6 位。"));
            return;
        }
        if (password != confirm) {
            QMessageBox::warning(this, tr("注册"), tr("两次输入的密码不一致。"));
            return;
        }

        QSqlQuery check(Database::instance().database());
        check.prepare(QStringLiteral("SELECT COUNT(*) FROM User WHERE USERNAME = ?"));
        check.addBindValue(userName);
        if (!check.exec() || !check.next()) {
            QMessageBox::critical(this, tr("注册"), tr("查询用户失败：%1").arg(check.lastError().text()));
            return;
        }
        if (check.value(0).toInt() > 0) {
            QMessageBox::warning(this, tr("注册"), tr("用户名“%1”已存在，请换一个。").arg(userName));
            return;
        }

        QSqlQuery insert(Database::instance().database());
        insert.prepare(QStringLiteral("INSERT INTO User (ID, FULLNAME, USERNAME, PASSWORD) VALUES (?,?,?,?)"));
        insert.addBindValue(Database::makeId());
        insert.addBindValue(fullName);
        insert.addBindValue(userName);
        insert.addBindValue(password);
        if (!insert.exec()) {
            QMessageBox::critical(this, tr("注册"), tr("写入数据库失败：%1").arg(insert.lastError().text()));
            return;
        }

        QMessageBox::information(this, tr("注册"), tr("注册成功，请使用新账号登录。"));
        accept();
    }

    QLineEdit *m_fullName = nullptr;
    QLineEdit *m_userName = nullptr;
    QLineEdit *m_password = nullptr;
    QLineEdit *m_confirm = nullptr;
};

} // namespace

LoginDialog::LoginDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::LoginDialog)
{
    ui->setupUi(this);

    // 提示行只用来显示校验信息，界面上不再出现任何默认账号、密码
    m_hintLabel = new QLabel(this);
    m_hintLabel->setWordWrap(true);
    m_hintLabel->setAlignment(Qt::AlignCenter);
    ui->mainLayout->insertWidget(ui->mainLayout->indexOf(ui->buttonSpacer), m_hintLabel);

    connect(ui->btnLogin, &QPushButton::clicked, this, &LoginDialog::tryLogin);
    connect(ui->btnRegister, &QPushButton::clicked, this, &LoginDialog::openRegister);
    connect(ui->btnQuit, &QPushButton::clicked, this, &QDialog::reject);
    connect(ui->lineEditPassword, &QLineEdit::returnPressed, this, &LoginDialog::tryLogin);

    ui->lineEditUser->setFocus();
}

LoginDialog::~LoginDialog()
{
    delete ui;
}

QString LoginDialog::userId() const
{
    return m_userId;
}

QString LoginDialog::userName() const
{
    return m_userName;
}

QString LoginDialog::fullName() const
{
    return m_fullName;
}

void LoginDialog::showHint(const QString &text, bool error)
{
    m_hintLabel->setText(text);
    m_hintLabel->setStyleSheet(error ? QStringLiteral("padding-top:6px;color:#c42b1c;")
                                     : QStringLiteral("padding-top:6px;color:#5a5a5a;"));
}

void LoginDialog::tryLogin()
{
    const QString userName = ui->lineEditUser->text().trimmed();
    const QString password = ui->lineEditPassword->text();

    if (userName.isEmpty() || password.isEmpty()) {
        showHint(tr("用户名和密码都不能为空"), true);
        return;
    }

    QSqlQuery query(Database::instance().database());
    query.prepare(QStringLiteral("SELECT ID, FULLNAME FROM User WHERE USERNAME = ? AND PASSWORD = ?"));
    query.addBindValue(userName);
    query.addBindValue(password);

    if (!query.exec()) {
        showHint(tr("查询失败：%1").arg(query.lastError().text()), true);
        return;
    }

    if (query.next()) {
        m_userId = query.value(0).toString();
        m_userName = userName;
        m_fullName = query.value(1).toString();
        accept();
        return;
    }

    // 登录失败次数累计到 3 次后直接退出，避免无限尝试
    ++m_failedAttempts;
    if (m_failedAttempts >= 3) {
        QMessageBox::warning(this, tr("登录失败"), tr("连续 3 次输入错误，程序将退出。"));
        reject();
        return;
    }

    showHint(tr("用户名或密码错误（第 %1 次，共 3 次机会）").arg(m_failedAttempts), true);
    ui->lineEditPassword->selectAll();
    ui->lineEditPassword->setFocus();
}

void LoginDialog::openRegister()
{
    RegisterDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        ui->lineEditUser->setText(dialog.userName());
        ui->lineEditPassword->clear();
        ui->lineEditPassword->setFocus();
        showHint(tr("注册成功，请输入密码登录"), false);
    }
}
