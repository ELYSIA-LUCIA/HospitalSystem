#include "patientmodel.h"

#include "database.h"

#include <QDate>
#include <QDateTime>
#include <QSqlError>
#include <QSqlRecord>
#include <QVariant>

PatientModel::PatientModel(QObject *parent, QSqlDatabase db)
    : QSqlTableModel(parent, db)
{
}

QString PatientModel::sexText(int sex)
{
    return sex == 2 ? QStringLiteral("女") : QStringLiteral("男");
}

int PatientModel::sexValue(const QString &text)
{
    return text.trimmed() == QStringLiteral("女") ? 2 : 1;
}

QString PatientModel::validationError() const
{
    return m_validationError;
}

QVariant PatientModel::data(const QModelIndex &index, int role) const
{
    if (role == Qt::DisplayRole && index.column() == ColSex) {
        const int sex = QSqlTableModel::data(index, Qt::DisplayRole).toInt();
        return sexText(sex);
    }
    if (role == Qt::TextAlignmentRole && index.column() == ColSex)
        return QVariant(Qt::AlignCenter);
    return QSqlTableModel::data(index, role);
}

Qt::ItemFlags PatientModel::flags(const QModelIndex &index) const
{
    Qt::ItemFlags itemFlags = QSqlTableModel::flags(index);
    // 编号和建档时间由程序维护，不允许手工修改
    if (index.column() == ColId || index.column() == ColCreated)
        itemFlags &= ~Qt::ItemIsEditable;
    return itemFlags;
}

QVariant PatientModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole) {
        switch (section) {
        case ColId:      return tr("编号");
        case ColIdCard:  return tr("身份证号");
        case ColName:    return tr("姓名");
        case ColSex:     return tr("性别");
        case ColDob:     return tr("出生日期");
        case ColHeight:  return tr("身高(cm)");
        case ColWeight:  return tr("体重(kg)");
        case ColMobile:  return tr("手机号");
        case ColAge:     return tr("年龄");
        case ColCreated: return tr("建档时间");
        default: break;
        }
    }
    return QSqlTableModel::headerData(section, orientation, role);
}

bool PatientModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (role != Qt::EditRole)
        return QSqlTableModel::setData(index, value, role);

    const QString text = value.toString().trimmed();
    m_validationError.clear();

    switch (index.column()) {
    case ColName:
        if (text.isEmpty()) {
            m_validationError = tr("姓名不能为空");
            return false;
        }
        if (text.size() > 30) {
            m_validationError = tr("姓名长度不能超过 30 个字符");
            return false;
        }
        return QSqlTableModel::setData(index, text, role);

    case ColIdCard: {
        if (text.isEmpty())
            return QSqlTableModel::setData(index, text, role);
        if (text.size() != 15 && text.size() != 18) {
            m_validationError = tr("身份证号应为 15 位或 18 位");
            return false;
        }
        return QSqlTableModel::setData(index, text, role);
    }

    case ColSex: {
        const QVariant raw = value;
        int sex = 0;
        if (raw.canConvert<int>() && raw.typeId() != QMetaType::QString)
            sex = raw.toInt();
        else
            sex = sexValue(text);
        if (sex != 1 && sex != 2) {
            m_validationError = tr("性别只能是男或女");
            return false;
        }
        return QSqlTableModel::setData(index, sex, role);
    }

    case ColDob: {
        const QDate date = QDate::fromString(text, QStringLiteral("yyyy-MM-dd"));
        if (text.isEmpty() || !date.isValid()) {
            m_validationError = tr("出生日期格式应为 yyyy-MM-dd");
            return false;
        }
        return QSqlTableModel::setData(index, date.toString(QStringLiteral("yyyy-MM-dd")), role);
    }

    case ColHeight:
    case ColWeight: {
        bool ok = false;
        const double number = text.toDouble(&ok);
        if (!ok || number <= 0 || number > 300) {
            m_validationError = tr("身高/体重应为 0~300 之间的数字");
            return false;
        }
        return QSqlTableModel::setData(index, number, role);
    }

    case ColMobile:
        if (text.isEmpty())
            return QSqlTableModel::setData(index, text, role);
        if (text.size() != 11 || !text.at(0).isDigit()) {
            m_validationError = tr("手机号应为 11 位数字");
            return false;
        }
        for (const QChar &ch : text) {
            if (!ch.isDigit()) {
                m_validationError = tr("手机号只能包含数字");
                return false;
            }
        }
        return QSqlTableModel::setData(index, text, role);

    case ColAge: {
        bool ok = false;
        const int age = text.toInt(&ok);
        if (!ok || age < 0 || age > 150) {
            m_validationError = tr("年龄应为 0~150 之间的整数");
            return false;
        }
        return QSqlTableModel::setData(index, age, role);
    }

    default:
        break;
    }

    return QSqlTableModel::setData(index, value, role);
}

bool PatientModel::insertPatientRow(int row, QString *errorMessage)
{
    if (!insertRow(row)) {
        m_validationError = tr("插入新记录失败：%1").arg(QSqlTableModel::lastError().text());
        if (errorMessage)
            *errorMessage = m_validationError;
        return false;
    }

    // 主键、建档时间、默认性别在这里统一填好，界面上就不用手动输入了
    const QString newId = Database::makeId();
    QSqlTableModel::setData(index(row, ColId), newId);
    QSqlTableModel::setData(index(row, ColSex), 1);
    QSqlTableModel::setData(index(row, ColDob), QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")));
    QSqlTableModel::setData(index(row, ColCreated),
                            QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    return true;
}
