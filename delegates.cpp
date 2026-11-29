#include "delegates.h"

#include "database.h"
#include "patientmodel.h"

#include <QComboBox>
#include <QDateEdit>
#include <QSqlQuery>
#include <QVariant>

// ---------------------------------------------------------------- 性别代理

SexDelegate::SexDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

QWidget *SexDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &,
                                   const QModelIndex &) const
{
    auto *combo = new QComboBox(parent);
    combo->addItem(QStringLiteral("男"), 1);
    combo->addItem(QStringLiteral("女"), 2);
    return combo;
}

void SexDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    auto *combo = qobject_cast<QComboBox *>(editor);
    if (!combo)
        return;
    const int sex = index.data(Qt::EditRole).toInt();
    combo->setCurrentIndex(combo->findData(sex));
}

void SexDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
                               const QModelIndex &index) const
{
    auto *combo = qobject_cast<QComboBox *>(editor);
    if (!combo)
        return;
    model->setData(index, combo->currentData(), Qt::EditRole);
}

void SexDelegate::updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                                       const QModelIndex &) const
{
    editor->setGeometry(option.rect);
}

// ---------------------------------------------------------------- 日期代理

DateDelegate::DateDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

QWidget *DateDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &,
                                    const QModelIndex &) const
{
    auto *edit = new QDateEdit(parent);
    edit->setCalendarPopup(true);
    edit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    return edit;
}

void DateDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    auto *dateEdit = qobject_cast<QDateEdit *>(editor);
    if (!dateEdit)
        return;
    const QDate date = QDate::fromString(index.data(Qt::EditRole).toString(), QStringLiteral("yyyy-MM-dd"));
    dateEdit->setDate(date.isValid() ? date : QDate::currentDate());
}

void DateDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
                                const QModelIndex &index) const
{
    auto *dateEdit = qobject_cast<QDateEdit *>(editor);
    if (!dateEdit)
        return;
    model->setData(index, dateEdit->date().toString(QStringLiteral("yyyy-MM-dd")), Qt::EditRole);
}

void DateDelegate::updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                                        const QModelIndex &) const
{
    editor->setGeometry(option.rect);
}

// ---------------------------------------------------------------- 科室代理

DepartmentDelegate::DepartmentDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

QWidget *DepartmentDelegate::createEditor(QWidget *parent, const QStyleOptionViewItem &,
                                          const QModelIndex &) const
{
    auto *combo = new QComboBox(parent);

    // 选项直接查科室表，新增科室后不用改代码
    QSqlQuery query(Database::instance().database());
    if (query.exec(QStringLiteral("SELECT ID, NAME FROM Department ORDER BY ID"))) {
        while (query.next())
            combo->addItem(query.value(1).toString(), query.value(0).toString());
    }
    return combo;
}

void DepartmentDelegate::setEditorData(QWidget *editor, const QModelIndex &index) const
{
    auto *combo = qobject_cast<QComboBox *>(editor);
    if (!combo)
        return;
    const QString departmentId = index.data(Qt::EditRole).toString();
    const int position = combo->findData(departmentId);
    combo->setCurrentIndex(position >= 0 ? position : 0);
}

void DepartmentDelegate::setModelData(QWidget *editor, QAbstractItemModel *model,
                                      const QModelIndex &index) const
{
    auto *combo = qobject_cast<QComboBox *>(editor);
    if (!combo)
        return;
    model->setData(index, combo->currentData().toString(), Qt::EditRole);
}

void DepartmentDelegate::updateEditorGeometry(QWidget *editor, const QStyleOptionViewItem &option,
                                              const QModelIndex &) const
{
    editor->setGeometry(option.rect);
}
