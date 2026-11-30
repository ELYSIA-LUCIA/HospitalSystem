#include "recorddialogs.h"

#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {

//! 三个对话框共用的按钮行：保存 / 取消
QDialogButtonBox *createButtonBox(QDialog *dialog)
{
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, dialog);
    if (QPushButton *save = buttons->button(QDialogButtonBox::Save)) {
        save->setText(QObject::tr("保存"));
        save->setDefault(true);
    }
    if (QPushButton *cancel = buttons->button(QDialogButtonBox::Cancel))
        cancel->setText(QObject::tr("取消"));
    return buttons;
}

//! 表单统一用右对齐的标签、固定的行距
QFormLayout *createFormLayout()
{
    auto *form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    form->setHorizontalSpacing(12);
    form->setVerticalSpacing(8);
    return form;
}

QLineEdit *createIdEdit(QWidget *parent)
{
    auto *edit = new QLineEdit(parent);
    edit->setReadOnly(true); // 编号由程序生成，不允许手工输入
    return edit;
}

void showWarning(QDialog *dialog, const QString &text, QWidget *focus)
{
    QMessageBox::warning(dialog, dialog->windowTitle(), text);
    if (focus)
        focus->setFocus();
}

} // namespace

// ---------------------------------------------------------------- 患者

PatientDialog::PatientDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("患者信息"));
    setMinimumWidth(380);

    m_id = createIdEdit(this);
    m_name = new QLineEdit(this);
    m_idCard = new QLineEdit(this);
    m_mobile = new QLineEdit(this);

    m_name->setPlaceholderText(tr("必填"));
    m_idCard->setPlaceholderText(tr("15 位或 18 位，可不填"));
    m_mobile->setPlaceholderText(tr("11 位数字，可不填"));

    m_sex = new QComboBox(this);
    m_sex->addItem(tr("男"), 1);
    m_sex->addItem(tr("女"), 2);

    m_dob = new QDateEdit(this);
    m_dob->setCalendarPopup(true);
    m_dob->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));

    m_height = new QDoubleSpinBox(this);
    m_height->setRange(1.0, 300.0);
    m_height->setDecimals(1);
    m_height->setSingleStep(0.5);
    m_height->setSuffix(tr(" cm"));

    m_weight = new QDoubleSpinBox(this);
    m_weight->setRange(1.0, 300.0);
    m_weight->setDecimals(1);
    m_weight->setSingleStep(0.5);
    m_weight->setSuffix(tr(" kg"));

    m_age = new QSpinBox(this);
    m_age->setRange(0, 150);
    m_age->setSuffix(tr(" 岁"));

    auto *form = createFormLayout();
    form->addRow(tr("编　　号："), m_id);
    form->addRow(tr("姓　　名："), m_name);
    form->addRow(tr("身 份 证："), m_idCard);
    form->addRow(tr("性　　别："), m_sex);
    form->addRow(tr("出生日期："), m_dob);
    form->addRow(tr("身　　高："), m_height);
    form->addRow(tr("体　　重："), m_weight);
    form->addRow(tr("手 机 号："), m_mobile);
    form->addRow(tr("年　　龄："), m_age);

    QDialogButtonBox *buttons = createButtonBox(this);
    connect(buttons, &QDialogButtonBox::accepted, this, &PatientDialog::onSave);
    connect(buttons, &QDialogButtonBox::rejected, this, &PatientDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 16);
    layout->addLayout(form);
    layout->addSpacing(6);
    layout->addWidget(buttons);

    setRecord(PatientRecord());
}

void PatientDialog::setRecord(const PatientRecord &record)
{
    m_id->setText(record.id.isEmpty() ? tr("（保存后自动生成）") : record.id);
    m_name->setText(record.name);
    m_idCard->setText(record.idCard);
    m_mobile->setText(record.mobile);
    m_sex->setCurrentIndex(record.sex == 2 ? 1 : 0);

    const QDate dob = QDate::fromString(record.dob, QStringLiteral("yyyy-MM-dd"));
    m_dob->setDate(dob.isValid() ? dob : QDate::currentDate());

    m_height->setValue(record.height > 0.0 ? record.height : 165.0);
    m_weight->setValue(record.weight > 0.0 ? record.weight : 55.0);
    m_age->setValue(record.age);

    m_name->setFocus();
}

PatientRecord PatientDialog::record() const
{
    PatientRecord record;
    record.id = m_id->text();
    record.name = m_name->text().trimmed();
    record.idCard = m_idCard->text().trimmed();
    record.mobile = m_mobile->text().trimmed();
    record.dob = m_dob->date().toString(QStringLiteral("yyyy-MM-dd"));
    record.sex = (m_sex->currentIndex() == 1) ? 2 : 1;
    record.height = m_height->value();
    record.weight = m_weight->value();
    record.age = m_age->value();
    return record;
}

void PatientDialog::onSave()
{
    // 只做最基本的校验，更细的规则交给 PatientModel::setData()
    if (m_name->text().trimmed().isEmpty()) {
        warn(tr("姓名不能为空。"), m_name);
        return;
    }

    const QString idCard = m_idCard->text().trimmed();
    if (!idCard.isEmpty() && idCard.size() != 15 && idCard.size() != 18) {
        warn(tr("身份证号应为 15 位或 18 位。"), m_idCard);
        return;
    }

    const QString mobile = m_mobile->text().trimmed();
    if (!mobile.isEmpty()) {
        bool valid = (mobile.size() == 11);
        for (const QChar &ch : mobile) {
            if (!ch.isDigit())
                valid = false;
        }
        if (!valid) {
            warn(tr("手机号应为 11 位数字。"), m_mobile);
            return;
        }
    }

    accept();
}

void PatientDialog::warn(const QString &text, QWidget *focus)
{
    showWarning(this, text, focus);
}

// ---------------------------------------------------------------- 医生

DoctorDialog::DoctorDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("医生信息"));
    setMinimumWidth(360);

    m_id = createIdEdit(this);
    m_employeeNo = new QLineEdit(this);
    m_name = new QLineEdit(this);
    m_department = new QComboBox(this);

    m_employeeNo->setPlaceholderText(tr("例如：E1005"));
    m_name->setPlaceholderText(tr("必填"));

    auto *form = createFormLayout();
    form->addRow(tr("编　　号："), m_id);
    form->addRow(tr("工　　号："), m_employeeNo);
    form->addRow(tr("姓　　名："), m_name);
    form->addRow(tr("科　　室："), m_department);

    QDialogButtonBox *buttons = createButtonBox(this);
    connect(buttons, &QDialogButtonBox::accepted, this, &DoctorDialog::onSave);
    connect(buttons, &QDialogButtonBox::rejected, this, &DoctorDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 16);
    layout->addLayout(form);
    layout->addSpacing(6);
    layout->addWidget(buttons);
}

void DoctorDialog::setDepartments(const QList<QPair<QString, QString>> &departments)
{
    m_department->clear();
    for (const auto &department : departments)
        m_department->addItem(department.second, department.first);
}

void DoctorDialog::setRecord(const DoctorRecord &record)
{
    m_id->setText(record.id.isEmpty() ? tr("（保存后自动生成）") : record.id);
    m_employeeNo->setText(record.employeeNo);
    m_name->setText(record.name);

    const int position = m_department->findData(record.departmentId);
    m_department->setCurrentIndex(position >= 0 ? position : 0);

    m_name->setFocus();
}

DoctorRecord DoctorDialog::record() const
{
    DoctorRecord record;
    record.id = m_id->text();
    record.employeeNo = m_employeeNo->text().trimmed();
    record.name = m_name->text().trimmed();
    record.departmentId = m_department->currentData().toString();
    return record;
}

void DoctorDialog::onSave()
{
    if (m_name->text().trimmed().isEmpty()) {
        warn(tr("姓名不能为空。"), m_name);
        return;
    }
    if (m_department->count() == 0) {
        warn(tr("还没有科室可选，请先在“科室管理”里添加科室。"), nullptr);
        return;
    }
    accept();
}

void DoctorDialog::warn(const QString &text, QWidget *focus)
{
    showWarning(this, text, focus);
}

// ---------------------------------------------------------------- 科室

DepartmentDialog::DepartmentDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("科室信息"));
    setMinimumWidth(320);

    m_id = createIdEdit(this);
    m_name = new QLineEdit(this);
    m_name->setPlaceholderText(tr("例如：内科"));

    auto *form = createFormLayout();
    form->addRow(tr("编　　号："), m_id);
    form->addRow(tr("科室名称："), m_name);

    QDialogButtonBox *buttons = createButtonBox(this);
    connect(buttons, &QDialogButtonBox::accepted, this, &DepartmentDialog::onSave);
    connect(buttons, &QDialogButtonBox::rejected, this, &DepartmentDialog::reject);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 16);
    layout->addLayout(form);
    layout->addSpacing(6);
    layout->addWidget(buttons);
}

void DepartmentDialog::setRecord(const DepartmentRecord &record)
{
    m_id->setText(record.id.isEmpty() ? tr("（保存后自动生成）") : record.id);
    m_name->setText(record.name);
    m_name->setFocus();
}

DepartmentRecord DepartmentDialog::record() const
{
    DepartmentRecord record;
    record.id = m_id->text();
    record.name = m_name->text().trimmed();
    return record;
}

void DepartmentDialog::onSave()
{
    if (m_name->text().trimmed().isEmpty()) {
        warn(tr("科室名称不能为空。"), m_name);
        return;
    }
    accept();
}

void DepartmentDialog::warn(const QString &text, QWidget *focus)
{
    showWarning(this, text, focus);
}
