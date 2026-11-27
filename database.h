#ifndef DATABASE_H
#define DATABASE_H

#include <QSqlDatabase>
#include <QString>

/*!
 * \brief 数据库访问入口（单例）
 *
 * 整个程序只维持一个 QSQLITE 连接，其他类通过 Database::instance().database()
 * 取得同一个 QSqlDatabase。建表、初始数据、连接失败提示都集中在这里，
 * 界面层不需要关心连接参数。
 */
class Database
{
public:
    static Database &instance();

    //! 打开指定路径的数据库文件；失败时通过 errorMessage 返回原因
    bool open(const QString &filePath, QString *errorMessage = nullptr);
    //! 从 dbconfig.ini 读取配置后打开（没有配置文件时用默认路径）
    bool openFromConfig(QString *errorMessage = nullptr);
    void close();

    bool isOpen() const;
    QSqlDatabase database() const;
    QString databasePath() const;
    QString lastError() const;

    //! 建表（已存在则跳过）
    bool ensureSchema(QString *errorMessage = nullptr);
    //! 首次运行时写入初始账号与示例数据
    bool seedIfEmpty(QString *errorMessage = nullptr);

    static QString defaultDatabasePath();
    static QString configFilePath();
    static QString makeId();

private:
    Database() = default;
    ~Database();
    Database(const Database &) = delete;
    Database &operator=(const Database &) = delete;

    bool execute(const QString &sql, QString *errorMessage);

    QSqlDatabase m_db;
    QString m_path;
    QString m_lastError;
};

#endif // DATABASE_H
