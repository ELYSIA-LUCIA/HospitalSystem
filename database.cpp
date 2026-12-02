#include "database.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

namespace {
const char *kConnectionName = "clinic_connection";
} // namespace

Database &Database::instance()
{
    static Database db;
    return db;
}

Database::~Database()
{
    close();
}

QString Database::defaultDatabasePath()
{
    // 数据库文件和 exe 放在一起，复制整个目录就能带走数据
    return QCoreApplication::applicationDirPath() + QStringLiteral("/clinic.db");
}

QString Database::configFilePath()
{
    return QCoreApplication::applicationDirPath() + QStringLiteral("/dbconfig.ini");
}

QString Database::makeId()
{
    // 主键统一用去横线的 UUID 前 12 位，够用且可读
    return QUuid::createUuid().toString(QUuid::WithoutBraces).remove(QLatin1Char('-')).left(12).toUpper();
}

QString Database::nextId(const QString &table, const QString &prefix, int digits)
{
    int maxNumber = 0;

    QSqlQuery query(m_db);
    query.prepare(QStringLiteral("SELECT ID FROM %1 WHERE ID LIKE ?").arg(table));
    query.addBindValue(prefix + QLatin1Char('%'));
    if (query.exec()) {
        while (query.next()) {
            const QString id = query.value(0).toString();
            bool ok = false;
            const int number = id.mid(prefix.size()).toInt(&ok);
            if (ok && number > maxNumber)
                maxNumber = number;
        }
    }

    return prefix + QStringLiteral("%1").arg(maxNumber + 1, digits, 10, QLatin1Char('0'));
}

bool Database::open(const QString &filePath, QString *errorMessage)
{
    close();

    m_path = filePath;
    const QFileInfo info(filePath);
    if (!info.absoluteDir().exists()) {
        m_lastError = QObject::tr("数据库所在目录不存在：%1").arg(info.absolutePath());
        if (errorMessage)
            *errorMessage = m_lastError;
        return false;
    }

    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QString::fromLatin1(kConnectionName));
    m_db.setDatabaseName(filePath);

    if (!m_db.open()) {
        m_lastError = QObject::tr("无法打开数据库文件：%1\n\n%2")
                          .arg(filePath, m_db.lastError().text());
        if (errorMessage)
            *errorMessage = m_lastError;

        m_db = QSqlDatabase();
        QSqlDatabase::removeDatabase(QString::fromLatin1(kConnectionName));
        return false;
    }

    // 外键约束默认是关闭的，打开后才能保证医生必须挂在已存在的科室下
    QSqlQuery pragma(m_db);
    pragma.exec(QStringLiteral("PRAGMA foreign_keys = ON"));

    return true;
}

bool Database::openFromConfig(QString *errorMessage)
{
    QString path = defaultDatabasePath();

    const QString configPath = configFilePath();
    if (QFileInfo::exists(configPath)) {
        QSettings settings(configPath, QSettings::IniFormat);
        const QString configured = settings.value(QStringLiteral("database/path")).toString().trimmed();
        if (!configured.isEmpty()) {
            // 相对路径按 exe 所在目录解析，方便整包拷贝
            path = QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(configured);
        }
    }

    if (!open(path, errorMessage))
        return false;

    if (!ensureSchema(errorMessage))
        return false;

    if (!seedIfEmpty(errorMessage))
        return false;

    return true;
}

void Database::close()
{
    if (m_db.isValid()) {
        const QString name = m_db.connectionName();
        if (m_db.isOpen())
            m_db.close();
        m_db = QSqlDatabase();
        QSqlDatabase::removeDatabase(name);
    }
}

bool Database::isOpen() const
{
    return m_db.isValid() && m_db.isOpen();
}

QSqlDatabase Database::database() const
{
    return m_db;
}

QString Database::databasePath() const
{
    return m_path;
}

QString Database::lastError() const
{
    return m_lastError;
}

bool Database::execute(const QString &sql, QString *errorMessage)
{
    QSqlQuery query(m_db);
    if (!query.exec(sql)) {
        m_lastError = QObject::tr("执行 SQL 失败：%1\n%2").arg(query.lastError().text(), sql);
        if (errorMessage)
            *errorMessage = m_lastError;
        return false;
    }
    return true;
}

bool Database::ensureSchema(QString *errorMessage)
{
    // 字段与模板给出的表结构一致，长度按 SQLite 的习惯放宽为 TEXT
    const QStringList statements = {
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS User ("
            " ID TEXT PRIMARY KEY,"
            " FULLNAME TEXT NOT NULL,"
            " USERNAME TEXT NOT NULL UNIQUE,"
            " PASSWORD TEXT NOT NULL)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS Department ("
            " ID TEXT PRIMARY KEY,"
            " NAME TEXT NOT NULL)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS Doctor ("
            " ID TEXT PRIMARY KEY,"
            " EMPLOYEENO TEXT,"
            " NAME TEXT NOT NULL,"
            " DEPARTMENT_ID TEXT REFERENCES Department(ID))"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS Patient ("
            " ID TEXT PRIMARY KEY,"
            " ID_CARD TEXT,"
            " NAME TEXT NOT NULL,"
            " SEX INTEGER NOT NULL DEFAULT 1,"
            " DOB TEXT,"
            " HEIGHT REAL,"
            " WEIGHT REAL,"
            " MOBILEPHONE TEXT,"
            " AGE INTEGER,"
            " CREATEDTIMESTAMP TEXT)"),
        QStringLiteral(
            "CREATE TABLE IF NOT EXISTS History ("
            " ID TEXT PRIMARY KEY,"
            " USER_ID TEXT REFERENCES User(ID),"
            " EVENT TEXT,"
            " TIMESTAMP TEXT)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_patient_name ON Patient(NAME)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_patient_card ON Patient(ID_CARD)"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_history_time ON History(TIMESTAMP)")
    };

    for (const QString &sql : statements) {
        if (!execute(sql, errorMessage))
            return false;
    }
    return true;
}

bool Database::seedIfEmpty(QString *errorMessage)
{
    QSqlQuery count(m_db);
    if (!count.exec(QStringLiteral("SELECT COUNT(*) FROM User")) || !count.next()) {
        m_lastError = QObject::tr("查询用户表失败：%1").arg(count.lastError().text());
        if (errorMessage)
            *errorMessage = m_lastError;
        return false;
    }
    if (count.value(0).toInt() > 0)
        return true;

    if (!m_db.transaction()) {
        m_lastError = QObject::tr("无法开启事务：%1").arg(m_db.lastError().text());
        if (errorMessage)
            *errorMessage = m_lastError;
        return false;
    }

    const QString now = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));

    struct UserSeed { const char *id; const char *fullName; const char *userName; const char *password; };
    const UserSeed users[] = {
        { "U001", "系统管理员", "admin", "123456" },
        { "U002", "张伟", "doctor01", "123456" },
    };

    struct DeptSeed { const char *id; const char *name; };
    const DeptSeed departments[] = {
        { "D01", "内科" }, { "D02", "外科" }, { "D03", "儿科" }, { "D04", "影像科" },
    };

    struct DoctorSeed { const char *id; const char *no; const char *name; const char *dept; };
    const DoctorSeed doctors[] = {
        { "DR01", "E1001", "张伟", "D01" },
        { "DR02", "E1002", "李静", "D02" },
        { "DR03", "E1003", "王强", "D03" },
        { "DR04", "E1004", "赵敏", "D04" },
    };

    struct PatientSeed { const char *id; const char *card; const char *name; int sex;
                          const char *dob; double height; double weight; const char *mobile; int age; };
    const PatientSeed patients[] = {
        { "P001", "440101199001011234", "陈建国", 1, "1990-01-01", 172.5, 68.0, "13800138001", 36 },
        { "P002", "440101198505054321", "林小梅", 2, "1985-05-05", 160.0, 52.5, "13900139002", 41 },
        { "P003", "440101200003037777", "黄子轩", 1, "2000-03-03", 178.0, 74.2, "13700137003", 26 },
        { "P004", "440101197812129999", "周慧敏", 2, "1978-12-12", 165.0, 58.0, "13600136004", 47 },
        { "P005", "440101201508081111", "吴梓涵", 2, "2015-08-08", 130.0, 28.5, "13500135005", 11 },
        { "P006", "440101196606062222", "郑国强", 1, "1966-06-06", 170.0, 80.0, "13400134006", 60 },
    };

    QSqlQuery insert(m_db);

    auto run = [&](const QString &sql, const QVariantList &values) -> bool {
        insert.prepare(sql);
        for (const QVariant &value : values)
            insert.addBindValue(value);
        if (!insert.exec()) {
            m_lastError = QObject::tr("写入初始数据失败：%1").arg(insert.lastError().text());
            return false;
        }
        return true;
    };

    bool ok = true;
    for (const UserSeed &u : users) {
        ok = ok && run(QStringLiteral("INSERT INTO User (ID, FULLNAME, USERNAME, PASSWORD) VALUES (?,?,?,?)"),
                       { QString::fromUtf8(u.id), QString::fromUtf8(u.fullName),
                         QString::fromUtf8(u.userName), QString::fromUtf8(u.password) });
    }
    for (const DeptSeed &d : departments) {
        ok = ok && run(QStringLiteral("INSERT INTO Department (ID, NAME) VALUES (?,?)"),
                       { QString::fromUtf8(d.id), QString::fromUtf8(d.name) });
    }
    for (const DoctorSeed &d : doctors) {
        ok = ok && run(QStringLiteral("INSERT INTO Doctor (ID, EMPLOYEENO, NAME, DEPARTMENT_ID) VALUES (?,?,?,?)"),
                       { QString::fromUtf8(d.id), QString::fromUtf8(d.no),
                         QString::fromUtf8(d.name), QString::fromUtf8(d.dept) });
    }
    for (const PatientSeed &p : patients) {
        ok = ok && run(QStringLiteral(
                           "INSERT INTO Patient (ID, ID_CARD, NAME, SEX, DOB, HEIGHT, WEIGHT, MOBILEPHONE, AGE, CREATEDTIMESTAMP)"
                           " VALUES (?,?,?,?,?,?,?,?,?,?)"),
                       { QString::fromUtf8(p.id), QString::fromUtf8(p.card), QString::fromUtf8(p.name),
                         p.sex, QString::fromUtf8(p.dob), p.height, p.weight,
                         QString::fromUtf8(p.mobile), p.age, now });
    }

    ok = ok && run(QStringLiteral("INSERT INTO History (ID, USER_ID, EVENT, TIMESTAMP) VALUES (?,?,?,?)"),
                   { makeId(), QStringLiteral("U001"), QObject::tr("初始化数据库并写入示例数据"), now });

    if (!ok) {
        m_db.rollback();
        if (errorMessage)
            *errorMessage = m_lastError;
        return false;
    }

    if (!m_db.commit()) {
        m_lastError = QObject::tr("提交初始数据失败：%1").arg(m_db.lastError().text());
        if (errorMessage)
            *errorMessage = m_lastError;
        return false;
    }

    return true;
}
