#ifndef RECORDDIALOGS_H
#define RECORDDIALOGS_H

#include <QDialog>
#include <QList>
#include <QPair>
#include <QString>

QT_BEGIN_NAMESPACE
class QComboBox;
class QDateEdit;
class QDoubleSpinBox;
class QLineEdit;
class QSpinBox;
class QWidget;
QT_END_NAMESPACE

//! 一条患者记录，对话框和主窗口之间用它传递数据
struct PatientRecord
{
    QString id;                 //!< 编号，新增时由程序生成
    QString name;
    QString idCard;
    QString mobile;
    QString dob;                //!< 出生日期，yyyy-MM-dd
    int sex = 1;                //!< 1 男 / 2 女
    double height = 165.0;      //!< cm
    double weight = 55.0;       //!< kg
    int age = 30;
};

/*!
 * \brief 患者信息对话框
 *
 * 表格本身不可编辑，所有录入都走这个窗体：字段校验放在对话框里做，
 * 点“保存”才 accept()，主窗口随后把数据写进 PatientModel。
 */
class PatientDialog : public QDialog
{
    Q_OBJECT

public:
    explicit PatientDialog(QWidget *parent = nullptr);

    void setRecord(const PatientRecord &record);
    PatientRecord record() const;

private:
    void onSave();
    void warn(const QString &text, QWidget *focus = nullptr);

    QLineEdit *m_id = nullptr;
    QLineEdit *m_name = nullptr;
    QLineEdit *m_idCard = nullptr;
    QComboBox *m_sex = nullptr;
    QDateEdit *m_dob = nullptr;
    QDoubleSpinBox *m_height = nullptr;
    QDoubleSpinBox *m_weight = nullptr;
    QLineEdit *m_mobile = nullptr;
    QSpinBox *m_age = nullptr;
};

//! 一条医生记录
struct DoctorRecord
{
    QString id;                 //!< 编号，新增时由程序生成
    QString employeeNo;
    QString name;
    QString departmentId;
};

/*!
 * \brief 医生信息对话框
 *
 * 科室用下拉框选择，选项由主窗口从 Department 表查出来传进去。
 */
class DoctorDialog : public QDialog
{
    Q_OBJECT

public:
    explicit DoctorDialog(QWidget *parent = nullptr);

    void setDepartments(const QList<QPair<QString, QString>> &departments);
    void setRecord(const DoctorRecord &record);
    DoctorRecord record() const;

private:
    void onSave();
    void warn(const QString &text, QWidget *focus = nullptr);

    QLineEdit *m_id = nullptr;
    QLineEdit *m_employeeNo = nullptr;
    QLineEdit *m_name = nullptr;
    QComboBox *m_department = nullptr;
};

//! 一条科室记录
struct DepartmentRecord
{
    QString id;                 //!< 编号，新增时由程序生成
    QString name;
};

//! 科室信息对话框
class DepartmentDialog : public QDialog
{
    Q_OBJECT

public:
    explicit DepartmentDialog(QWidget *parent = nullptr);

    void setRecord(const DepartmentRecord &record);
    DepartmentRecord record() const;

private:
    void onSave();
    void warn(const QString &text, QWidget *focus = nullptr);

    QLineEdit *m_id = nullptr;
    QLineEdit *m_name = nullptr;
};

#endif // RECORDDIALOGS_H
