#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QString>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QResizeEvent;
class QSortFilterProxyModel;
class QSqlTableModel;
class QTableView;
class QToolBar;
class PatientModel;

/* 主窗口 */
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(const QString &userId, const QString &userName, const QString &fullName,
                        QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void onPageSelected(int index);
    void onStackedPageChanged(int index);
    void showHome();
    void showPatientPage();
    void showDoctorPage();
    void showDeptPage();

    void onSearchTextChanged(const QString &text);
    void onClearSearch();
    void onAddRecord();
    void onEditRecord();
    void onDeleteRecord();
    void onRefresh();
    void onAbout();

private:
    enum Page {
        PageHome = 0,
        PagePatient,
        PageDoctor,
        PageDept
    };

    void setupToolBar();
    void setupModels();
    void setupViews();
    void setupStatusBar();
    void setupConnections();

    void switchToPage(int index);
    QSqlTableModel *currentModel() const;
    QSortFilterProxyModel *currentProxy() const;
    QTableView *currentView() const;
    int currentNameColumn() const;
    QString currentPageName() const;
    void updateUiState();
    void clearTableSelection();
    //! 按内容计算列宽，并把整行铺满；内容超宽时压缩，文字由视图自动省略
    void fitTableColumns(QTableView *view);
    //! 点击表格或页面的空白处时取消选中
    bool eventFilter(QObject *watched, QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

    //! 三个页面的“添加/修改”都用独立对话框录入
    void addPatient();
    void editPatient();
    void addDoctor();
    void editDoctor();
    void addDepartment();
    void editDepartment();

    void logEvent(const QString &event);
    void applySearch();

    Ui::MainWindow *ui;
    QString m_userId;
    QString m_userName;
    QString m_fullName;

private:
    QToolBar *m_toolBar = nullptr;
    QComboBox *m_pageCombo = nullptr;
    QLineEdit *m_searchEdit = nullptr;
    QPushButton *m_searchButton = nullptr;
    QPushButton *m_clearButton = nullptr;
    QPushButton *m_addButton = nullptr;
    QPushButton *m_editButton = nullptr;
    QPushButton *m_deleteButton = nullptr;
    QPushButton *m_refreshButton = nullptr;
    QLabel *m_userLabel = nullptr;
    QLabel *m_studentLabel = nullptr;

    PatientModel *m_patientModel = nullptr;
    QSqlTableModel *m_doctorModel = nullptr;
    QSqlTableModel *m_deptModel = nullptr;

    QSortFilterProxyModel *m_patientProxy = nullptr;
    QSortFilterProxyModel *m_doctorProxy = nullptr;
    QSortFilterProxyModel *m_deptProxy = nullptr;
};

#endif // MAINWINDOW_H
