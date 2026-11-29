#ifndef PATIENTMODEL_H
#define PATIENTMODEL_H

#include <QSqlTableModel>

/*!
 * \brief 患者表的数据模型
 *
 * 在 QSqlTableModel 的基础上做了三件事：
 *  1. 把数据库里存的性别 1/2 显示成“男/女”；
 *  2. 表头改成中文；
 *  3. 在 setData() 里做字段校验，姓名不能为空、手机号必须 11 位等，
 *     非法数据不会被写进模型，界面层只要看返回值就知道该不该提示。
 */
class PatientModel : public QSqlTableModel
{
    Q_OBJECT

public:
    enum Column {
        ColId = 0,      //!< 编号
        ColIdCard,      //!< 身份证号
        ColName,        //!< 姓名
        ColSex,         //!< 性别（1 男 / 2 女）
        ColDob,         //!< 出生日期
        ColHeight,      //!< 身高
        ColWeight,      //!< 体重
        ColMobile,      //!< 手机号
        ColAge,         //!< 年龄
        ColCreated      //!< 建档时间
    };

    explicit PatientModel(QObject *parent = nullptr, QSqlDatabase db = QSqlDatabase());

    QVariant data(const QModelIndex &index, int role) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;

    //! 在当前行上方插入一条带默认值的新记录（编号、建档时间自动生成）
    bool insertPatientRow(int row, QString *errorMessage);

    //! 最近一次校验失败的原因（与基类的 lastError() 区分开）
    QString validationError() const;

    static QString sexText(int sex);
    static int sexValue(const QString &text);

private:
    mutable QString m_validationError;
};

#endif // PATIENTMODEL_H
