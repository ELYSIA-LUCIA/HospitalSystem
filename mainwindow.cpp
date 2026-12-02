#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "database.h"
#include "delegates.h"
#include "patientmodel.h"
#include "recorddialogs.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QDateTime>
#include <QEvent>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QResizeEvent>
#include <QSignalBlocker>
#include <QSortFilterProxyModel>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlTableModel>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTableView>
#include <QToolBar>
#include <QVariant>

namespace {//! 医生表、科室表的列顺序（与建表语句一致）
constexpr int kDoctorDeptColumn = 3;
constexpr int kDoctorNameColumn = 2;
constexpr int kDeptNameColumn = 1;

//! 要写进模型的一列数据
struct ColumnValue
{
    int column;
    QVariant value;
};

//! 把一条患者记录写进模型并提交；失败时回滚，模型保持数据库里的样子
bool savePatientRecord(PatientModel *model, const PatientRecord &record, int row, QString *error,
                       QString *savedId = nullptr)
{
    if (row < 0) {
        if (!model->insertPatientRow(0, error))
            return false;
        row = 0;
        if (savedId)
            *savedId = model->index(row, PatientModel::ColId).data().toString();
    }

    const ColumnValue values[] = {
        { PatientModel::ColIdCard, record.idCard },
        { PatientModel::ColName, record.name },
        { PatientModel::ColSex, record.sex },
        { PatientModel::ColDob, record.dob },
        { PatientModel::ColHeight, record.height },
        { PatientModel::ColWeight, record.weight },
        { PatientModel::ColMobile, record.mobile },
        { PatientModel::ColAge, record.age },
    };

    for (const ColumnValue &item : values) {
        if (!model->setData(model->index(row, item.column), item.value)) {
            *error = model->validationError();
            model->revertAll();
            return false;
        }
    }

    if (!model->submitAll()) {
        *error = model->lastError().text();
        model->revertAll();
        return false;
    }
    return true;
}

//! 医生、科室两个模型没有自定义校验，直接 setData 后提交即可
bool savePlainRecord(QSqlTableModel *model, const ColumnValue *values, int count,
                     const QString &newId, int row, QString *error)
{
    if (row < 0) {
        if (!model->insertRow(0)) {
            *error = model->lastError().text();
            return false;
        }
        if (!newId.isEmpty())
            model->setData(model->index(0, 0), newId);
        row = 0;
    }

    for (int i = 0; i < count; ++i) {
        if (!model->setData(model->index(row, values[i].column), values[i].value)) {
            *error = model->lastError().text();
            model->revertAll();
            return false;
        }
    }

    if (!model->submitAll()) {
        *error = model->lastError().text();
        model->revertAll();
        return false;
    }
    return true;
}

//! 保存后把这条记录选中并滚到可见位置，省得用户自己找
void selectRecordById(QSqlTableModel *model, QSortFilterProxyModel *proxy, QTableView *view,
                      const QString &id)
{
    if (!model || !proxy || !view || id.isEmpty())
        return;

    const QModelIndexList matches = model->match(model->index(0, 0), Qt::DisplayRole, id, 1,
                                                 Qt::MatchExactly);
    if (matches.isEmpty())
        return;

    const QModelIndex index = proxy->mapFromSource(matches.first());
    if (!index.isValid())
        return;

    view->setCurrentIndex(index);
    view->scrollTo(index, QAbstractItemView::PositionAtCenter);
}

PatientRecord readPatientRecord(const PatientModel *model, int row)
{
    PatientRecord record;
    record.id = model->index(row, PatientModel::ColId).data().toString();
    record.name = model->index(row, PatientModel::ColName).data().toString();
    record.idCard = model->index(row, PatientModel::ColIdCard).data().toString();
    record.mobile = model->index(row, PatientModel::ColMobile).data().toString();
    record.dob = model->index(row, PatientModel::ColDob).data().toString();
    record.sex = model->index(row, PatientModel::ColSex).data(Qt::EditRole).toInt();
    record.height = model->index(row, PatientModel::ColHeight).data().toDouble();
    record.weight = model->index(row, PatientModel::ColWeight).data().toDouble();
    record.age = model->index(row, PatientModel::ColAge).data().toInt();
    return record;
}

DoctorRecord readDoctorRecord(const QSqlTableModel *model, int row)
{
    DoctorRecord record;
    record.id = model->index(row, 0).data().toString();
    record.employeeNo = model->index(row, 1).data().toString();
    record.name = model->index(row, 2).data().toString();
    record.departmentId = model->index(row, kDoctorDeptColumn).data().toString();
    return record;
}

DepartmentRecord readDepartmentRecord(const QSqlTableModel *model, int row)
{
    DepartmentRecord record;
    record.id = model->index(row, 0).data().toString();
    record.name = model->index(row, kDeptNameColumn).data().toString();
    return record;
}

//! 医生对话框里的科室下拉选项：(编号, 名称)
QList<QPair<QString, QString>> departmentOptions()
{
    QList<QPair<QString, QString>> options;
    QSqlQuery query(Database::instance().database());
    if (query.exec(QStringLiteral("SELECT ID, NAME FROM Department ORDER BY ID"))) {
        while (query.next())
            options.append({ query.value(0).toString(), query.value(1).toString() });
    }
    return options;
}
} // namespace

MainWindow::MainWindow(const QString &userId, const QString &userName, const QString &fullName,
                       QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_userId(userId)
    , m_userName(userName)
    , m_fullName(fullName)
{
    ui->setupUi(this);

    setWindowTitle(tr("医院诊疗信息管理系统 - %1").arg(fullName));

    setupToolBar();
    setupModels();
    setupViews();
    setupStatusBar();
    setupConnections();

    switchToPage(PageHome);
    logEvent(tr("登录系统"));
}

MainWindow::~MainWindow()
{
    delete ui;
}

// ---------------------------------------------------------------- 工具栏

void MainWindow::setupToolBar()
{
    m_toolBar = addToolBar(tr("主工具栏"));
    m_toolBar->setObjectName(QStringLiteral("mainToolBar"));
    m_toolBar->setMovable(false);
    m_toolBar->setToolButtonStyle(Qt::ToolButtonTextOnly);

    m_pageCombo = new QComboBox(this);
    m_pageCombo->addItems({ tr("首页"), tr("患者管理"), tr("医生管理"), tr("科室管理") });
    m_pageCombo->setMinimumWidth(100);

    m_toolBar->addWidget(m_pageCombo);
    m_toolBar->addSeparator();

    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(tr("按姓名 / 身份证 / 手机号筛选"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setMinimumWidth(160);
    m_searchButton = new QPushButton(tr("查找"), this);
    m_clearButton = new QPushButton(tr("清除"), this);

    m_toolBar->addWidget(m_searchEdit);
    m_toolBar->addWidget(m_searchButton);
    m_toolBar->addWidget(m_clearButton);
    m_toolBar->addSeparator();

    m_addButton = new QPushButton(tr("添加"), this);
    m_editButton = new QPushButton(tr("修改"), this);
    m_deleteButton = new QPushButton(tr("删除"), this);
    m_refreshButton = new QPushButton(tr("刷新"), this);

    m_toolBar->addWidget(m_addButton);
    m_toolBar->addWidget(m_editButton);
    m_toolBar->addWidget(m_deleteButton);
    m_toolBar->addWidget(m_refreshButton);
}

// ---------------------------------------------------------------- 模型

void MainWindow::setupModels()
{
    QSqlDatabase db = Database::instance().database();

    m_patientModel = new PatientModel(this, db);
    m_patientModel->setTable(QStringLiteral("Patient"));
    m_patientModel->setEditStrategy(QSqlTableModel::OnManualSubmit);
    m_patientModel->setSort(PatientModel::ColId, Qt::AscendingOrder);
    m_patientModel->select();

    m_doctorModel = new QSqlTableModel(this, db);
    m_doctorModel->setTable(QStringLiteral("Doctor"));
    m_doctorModel->setEditStrategy(QSqlTableModel::OnManualSubmit);
    m_doctorModel->select();
    m_doctorModel->setHeaderData(0, Qt::Horizontal, tr("编号"));
    m_doctorModel->setHeaderData(1, Qt::Horizontal, tr("工号"));
    m_doctorModel->setHeaderData(2, Qt::Horizontal, tr("姓名"));
    m_doctorModel->setHeaderData(3, Qt::Horizontal, tr("科室编号"));

    m_deptModel = new QSqlTableModel(this, db);
    m_deptModel->setTable(QStringLiteral("Department"));
    m_deptModel->setEditStrategy(QSqlTableModel::OnManualSubmit);
    m_deptModel->select();
    m_deptModel->setHeaderData(0, Qt::Horizontal, tr("科室编号"));
    m_deptModel->setHeaderData(1, Qt::Horizontal, tr("科室名称"));

    // 三个代理模型：只改变显示内容，不影响数据库里的数据
    m_patientProxy = new QSortFilterProxyModel(this);
    m_patientProxy->setSourceModel(m_patientModel);
    m_patientProxy->setFilterKeyColumn(-1); // -1 表示所有列都参与匹配

    m_doctorProxy = new QSortFilterProxyModel(this);
    m_doctorProxy->setSourceModel(m_doctorModel);
    m_doctorProxy->setFilterKeyColumn(-1);

    m_deptProxy = new QSortFilterProxyModel(this);
    m_deptProxy->setSourceModel(m_deptModel);
    m_deptProxy->setFilterKeyColumn(-1);
}

void MainWindow::setupViews()
{
    auto configure = [this](QTableView *view) {
        view->setSelectionBehavior(QAbstractItemView::SelectRows);
        view->setSelectionMode(QAbstractItemView::SingleSelection);
        view->setAlternatingRowColors(true);
        view->horizontalHeader()->setStretchLastSection(false);
        view->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        view->verticalHeader()->setVisible(false);

        // 表格只负责显示和选择，录入统一走“添加/修改”对话框，
        // 这样双击、误触都不会把数据改掉
        view->setEditTriggers(QAbstractItemView::NoEditTriggers);

        // 选中行用浅色底，不用系统强调色那种深色块
        view->setStyleSheet(QStringLiteral(
            "QTableView { alternate-background-color: #f7f8fa;"
            " selection-background-color: #dbe7f6; selection-color: #1b1b1b; }"
            "QTableView::item:selected { background: #dbe7f6; color: #1b1b1b; }"
            "QTableView::item:selected:!active { background: #e8eef7; color: #1b1b1b; }"));

        // 点表格里的空白处要能取消选中
        view->viewport()->installEventFilter(this);
    };

    configure(ui->patientView);
    configure(ui->doctorView);
    configure(ui->deptView);

    ui->patientView->setModel(m_patientProxy);
    ui->patientView->setItemDelegateForColumn(PatientModel::ColSex, new SexDelegate(this));
    ui->patientView->setItemDelegateForColumn(PatientModel::ColDob, new DateDelegate(this));

    ui->doctorView->setModel(m_doctorProxy);
    ui->doctorView->setItemDelegateForColumn(kDoctorDeptColumn, new DepartmentDelegate(this));

    ui->deptView->setModel(m_deptProxy);

    // 数据一变就重算列宽：长内容把列撑开，短内容不浪费空间
    auto watchTable = [this](QAbstractItemModel *model, QTableView *view) {
        const auto refit = [this, view]() { fitTableColumns(view); };
        connect(model, &QAbstractItemModel::modelReset, this, refit);
        connect(model, &QAbstractItemModel::layoutChanged, this, refit);
        connect(model, &QAbstractItemModel::dataChanged, this, refit);
        connect(model, &QAbstractItemModel::rowsInserted, this, refit);
        connect(model, &QAbstractItemModel::rowsRemoved, this, refit);
    };
    watchTable(m_patientProxy, ui->patientView);
    watchTable(m_doctorProxy, ui->doctorView);
    watchTable(m_deptProxy, ui->deptView);

    for (QTableView *view : { ui->patientView, ui->doctorView, ui->deptView })
        fitTableColumns(view);

    // 点在页面空白处同样取消选中
    const QList<QWidget *> pages = { ui->pageHome, ui->pagePatient, ui->pageDoctor, ui->pageDept };
    for (QWidget *page : pages)
        page->installEventFilter(this);
}

void MainWindow::setupStatusBar()
{
    m_userLabel = new QLabel(tr("当前用户：%1（%2）").arg(m_fullName, m_userName), this);
    m_studentLabel = new QLabel(tr("卢泓涛 2024414290226"), this);
    m_studentLabel->setStyleSheet(QStringLiteral("color:#555555;"));

    statusBar()->addWidget(m_userLabel);
    statusBar()->addPermanentWidget(m_studentLabel);
}

void MainWindow::setupConnections()
{
    connect(m_pageCombo, &QComboBox::currentIndexChanged, this, &MainWindow::onPageSelected);
    connect(ui->stackedPages, &QStackedWidget::currentChanged, this, &MainWindow::onStackedPageChanged);
    connect(m_searchEdit, &QLineEdit::textChanged, this, &MainWindow::onSearchTextChanged);
    connect(m_searchButton, &QPushButton::clicked, this, &MainWindow::applySearch);
    connect(m_clearButton, &QPushButton::clicked, this, &MainWindow::onClearSearch);
    connect(m_addButton, &QPushButton::clicked, this, &MainWindow::onAddRecord);
    connect(m_editButton, &QPushButton::clicked, this, &MainWindow::onEditRecord);
    connect(m_deleteButton, &QPushButton::clicked, this, &MainWindow::onDeleteRecord);
    connect(m_refreshButton, &QPushButton::clicked, this, &MainWindow::onRefresh);

    connect(ui->btnHomePatient, &QPushButton::clicked, this, &MainWindow::showPatientPage);
    connect(ui->btnHomeDoctor, &QPushButton::clicked, this, &MainWindow::showDoctorPage);
    connect(ui->btnHomeDept, &QPushButton::clicked, this, &MainWindow::showDeptPage);

    connect(ui->actionExit, &QAction::triggered, this, &MainWindow::close);
    connect(ui->actionAbout, &QAction::triggered, this, &MainWindow::onAbout);
    connect(ui->actionHome, &QAction::triggered, this, &MainWindow::showHome);
    connect(ui->actionPatient, &QAction::triggered, this, &MainWindow::showPatientPage);
    connect(ui->actionDoctor, &QAction::triggered, this, &MainWindow::showDoctorPage);
    connect(ui->actionDept, &QAction::triggered, this, &MainWindow::showDeptPage);

}

// ---------------------------------------------------------------- 页面切换

void MainWindow::switchToPage(int index)
{
    if (index < 0 || index >= ui->stackedPages->count())
        return;

    ui->stackedPages->setCurrentIndex(index);
}

void MainWindow::onPageSelected(int index)
{
    switchToPage(index);
}

void MainWindow::onStackedPageChanged(int index)
{
    // 不管是从下拉框、首页按钮还是菜单切换，都在这里统一刷新界面状态
    if (m_pageCombo->currentIndex() != index) {
        const QSignalBlocker blocker(m_pageCombo);
        m_pageCombo->setCurrentIndex(index);
    }
    updateUiState();
}

void MainWindow::showHome() { switchToPage(PageHome); }
void MainWindow::showPatientPage() { switchToPage(PagePatient); }
void MainWindow::showDoctorPage() { switchToPage(PageDoctor); }
void MainWindow::showDeptPage() { switchToPage(PageDept); }

void MainWindow::updateUiState()
{
    const int page = ui->stackedPages->currentIndex();
    const bool editable = (page == PagePatient || page == PageDoctor || page == PageDept);

    m_searchEdit->setEnabled(editable);
    m_searchButton->setEnabled(editable);
    m_clearButton->setEnabled(editable);
    m_addButton->setEnabled(editable);
    m_editButton->setEnabled(editable);
    m_deleteButton->setEnabled(editable);

    // 切到某个页面时，按它现在的宽度重新分配列宽
    if (QTableView *view = currentView())
        fitTableColumns(view);
}

// ---------------------------------------------------------------- 选中状态

void MainWindow::clearTableSelection()
{
    const QList<QTableView *> views = { ui->patientView, ui->doctorView, ui->deptView };
    for (QTableView *view : views) {
        view->clearSelection();
        view->setCurrentIndex(QModelIndex());
    }
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress) {
        const auto *mouseEvent = static_cast<QMouseEvent *>(event);
        if (auto *view = qobject_cast<QTableView *>(watched->parent())) {
            // 点在表格里没有行的地方（最后一行的下方）才取消选中
            if (!view->indexAt(mouseEvent->position().toPoint()).isValid())
                clearTableSelection();
        } else {
            // 点在页面背景等空白处
            clearTableSelection();
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);

    // 窗口尺寸变了，按新的可视宽度重新分配列宽
    if (QTableView *view = currentView())
        fitTableColumns(view);
}

void MainWindow::fitTableColumns(QTableView *view)
{
    if (!view || !view->model())
        return;

    const int columns = view->model()->columnCount();
    if (columns == 0)
        return;

    view->horizontalHeader()->setStretchLastSection(false);

    // 每列只按自己的内容定宽：短内容就窄，长内容才撑开
    view->resizeColumnsToContents();

    int contentWidth = 0;
    for (int column = 0; column < columns; ++column)
        contentWidth += view->columnWidth(column);

    const int available = view->viewport()->width();
    if (available <= 0 || contentWidth <= available)
        return; // 放得下就保持原样，右边留白，不硬撑满整行

    // 内容比窗口还宽：按比例压缩到看得下的范围，放不下的文字由视图自动省略
    const double scale = double(available) / double(contentWidth);
    int used = 0;
    for (int column = 0; column < columns - 1; ++column) {
        const int width = qMax(56, int(view->columnWidth(column) * scale));
        view->setColumnWidth(column, width);
        used += width;
    }
    view->setColumnWidth(columns - 1, qMax(56, available - used));
}

QSqlTableModel *MainWindow::currentModel() const
{
    switch (ui->stackedPages->currentIndex()) {
    case PagePatient: return m_patientModel;
    case PageDoctor:  return m_doctorModel;
    case PageDept:    return m_deptModel;
    default:          return nullptr;
    }
}

QSortFilterProxyModel *MainWindow::currentProxy() const
{
    switch (ui->stackedPages->currentIndex()) {
    case PagePatient: return m_patientProxy;
    case PageDoctor:  return m_doctorProxy;
    case PageDept:    return m_deptProxy;
    default:          return nullptr;
    }
}

QTableView *MainWindow::currentView() const
{
    switch (ui->stackedPages->currentIndex()) {
    case PagePatient: return ui->patientView;
    case PageDoctor:  return ui->doctorView;
    case PageDept:    return ui->deptView;
    default:          return nullptr;
    }
}

int MainWindow::currentNameColumn() const
{
    switch (ui->stackedPages->currentIndex()) {
    case PagePatient: return PatientModel::ColName;
    case PageDoctor:  return kDoctorNameColumn;
    case PageDept:    return kDeptNameColumn;
    default:          return 0;
    }
}

QString MainWindow::currentPageName() const
{
    return m_pageCombo->currentText();
}

// ---------------------------------------------------------------- 查询

void MainWindow::onSearchTextChanged(const QString &text)
{
    Q_UNUSED(text)
    applySearch();
}

void MainWindow::applySearch()
{
    QSortFilterProxyModel *proxy = currentProxy();
    if (!proxy) {
        statusBar()->showMessage(tr("当前页面不支持查询"), 2000);
        return;
    }

    const QString key = m_searchEdit->text().trimmed();
    proxy->setFilterFixedString(key);

    if (proxy->rowCount() == 0)
        statusBar()->showMessage(tr("未找到匹配“%1”的记录").arg(key), 4000);
    else
        statusBar()->showMessage(tr("当前显示 %1 条记录").arg(proxy->rowCount()), 3000);
}

void MainWindow::onClearSearch()
{
    m_searchEdit->clear();
    QSortFilterProxyModel *proxy = currentProxy();
    if (proxy)
        proxy->setFilterFixedString(QString());
    statusBar()->showMessage(tr("已清除查询条件"), 2000);
}

// ---------------------------------------------------------------- 增删改

void MainWindow::onAddRecord()
{
    // 新记录如果被筛选条件挡住会看不到，先清掉条件
    m_searchEdit->clear();

    switch (ui->stackedPages->currentIndex()) {
    case PagePatient: addPatient(); break;
    case PageDoctor: addDoctor(); break;
    case PageDept: addDepartment(); break;
    default: break;
    }
}

void MainWindow::onEditRecord()
{
    switch (ui->stackedPages->currentIndex()) {
    case PagePatient: editPatient(); break;
    case PageDoctor: editDoctor(); break;
    case PageDept: editDepartment(); break;
    default: break;
    }
}

void MainWindow::onDeleteRecord()
{
    QSqlTableModel *model = currentModel();
    QTableView *view = currentView();
    QSortFilterProxyModel *proxy = currentProxy();
    if (!model || !view || !proxy)
        return;

    const QModelIndexList selected = view->selectionModel()->selectedRows();
    if (selected.isEmpty()) {
        QMessageBox::information(this, tr("删除"), tr("请先在表格中选中要删除的一行。"));
        return;
    }

    const QModelIndex sourceIndex = proxy->mapToSource(selected.first());
    const QString name = model->index(sourceIndex.row(), currentNameColumn()).data().toString();

    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, tr("删除确认"),
        tr("确定删除“%1”吗？\n删除后会立即写入数据库。").arg(name),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (answer != QMessageBox::Yes)
        return;

    model->removeRow(sourceIndex.row());
    if (!model->submitAll()) {
        const QString reason = model->lastError().text();
        model->revertAll();

        // 科室下还有医生之类的引用关系时，SQLite 会报外键错误
        if (reason.contains(QStringLiteral("FOREIGN KEY"), Qt::CaseInsensitive)) {
            QMessageBox::warning(this, tr("删除失败"),
                                 tr("“%1”还被其他表引用（例如科室下还有医生），不能删除。").arg(name));
            return;
        }
        QMessageBox::critical(this, tr("删除失败"), tr("写入数据库时出错：\n%1").arg(reason));
        return;
    }

    logEvent(tr("删除%1：%2").arg(currentPageName(), name));
    statusBar()->showMessage(tr("已删除“%1”").arg(name), 3000);
}

void MainWindow::addPatient()
{
    PatientDialog dialog(this);
    dialog.setWindowTitle(tr("添加患者信息"));
    dialog.setRecord(PatientRecord());

    // 校验失败时对话框会重新打开，已经填好的内容不会丢
    while (dialog.exec() == QDialog::Accepted) {
        const PatientRecord record = dialog.record();
        QString error;
        QString newId;
        if (savePatientRecord(m_patientModel, record, -1, &error, &newId)) {
            selectRecordById(m_patientModel, m_patientProxy, ui->patientView, newId);
            logEvent(tr("新增患者：%1").arg(record.name));
            statusBar()->showMessage(tr("已添加患者“%1”").arg(record.name), 4000);
            return;
        }
        QMessageBox::warning(&dialog, tr("添加患者"), error);
    }
}

void MainWindow::editPatient()
{
    const QModelIndexList selected = ui->patientView->selectionModel()->selectedRows();
    if (selected.isEmpty()) {
        QMessageBox::information(this, tr("修改"), tr("请先在表格中选中要修改的一行。"));
        return;
    }

    const int row = m_patientProxy->mapToSource(selected.first()).row();
    PatientDialog dialog(this);
    dialog.setWindowTitle(tr("修改患者信息"));
    dialog.setRecord(readPatientRecord(m_patientModel, row));

    while (dialog.exec() == QDialog::Accepted) {
        const PatientRecord record = dialog.record();
        QString error;
        if (savePatientRecord(m_patientModel, record, row, &error)) {
            selectRecordById(m_patientModel, m_patientProxy, ui->patientView, record.id);
            logEvent(tr("修改患者：%1").arg(record.name));
            statusBar()->showMessage(tr("已保存患者“%1”的修改").arg(record.name), 4000);
            return;
        }
        QMessageBox::warning(&dialog, tr("修改患者"), error);
    }
}

void MainWindow::addDoctor()
{
    DoctorDialog dialog(this);
    dialog.setWindowTitle(tr("添加医生信息"));
    dialog.setDepartments(departmentOptions());
    dialog.setRecord(DoctorRecord());

    while (dialog.exec() == QDialog::Accepted) {
        const DoctorRecord record = dialog.record();
        const ColumnValue values[] = {
            { 1, record.employeeNo },
            { kDoctorNameColumn, record.name },
            { kDoctorDeptColumn, record.departmentId },
        };

        QString error;
        const QString newId = Database::instance().nextId(QStringLiteral("Doctor"),
                                                          QStringLiteral("DR"), 2);
        if (savePlainRecord(m_doctorModel, values, 3, newId, -1, &error)) {
            selectRecordById(m_doctorModel, m_doctorProxy, ui->doctorView, newId);
            logEvent(tr("新增医生：%1").arg(record.name));
            statusBar()->showMessage(tr("已添加医生“%1”").arg(record.name), 4000);
            return;
        }
        QMessageBox::warning(&dialog, tr("添加医生"), error);
    }
}

void MainWindow::editDoctor()
{
    const QModelIndexList selected = ui->doctorView->selectionModel()->selectedRows();
    if (selected.isEmpty()) {
        QMessageBox::information(this, tr("修改"), tr("请先在表格中选中要修改的一行。"));
        return;
    }

    const int row = m_doctorProxy->mapToSource(selected.first()).row();
    DoctorDialog dialog(this);
    dialog.setWindowTitle(tr("修改医生信息"));
    dialog.setDepartments(departmentOptions());
    dialog.setRecord(readDoctorRecord(m_doctorModel, row));

    while (dialog.exec() == QDialog::Accepted) {
        const DoctorRecord record = dialog.record();
        const ColumnValue values[] = {
            { 1, record.employeeNo },
            { kDoctorNameColumn, record.name },
            { kDoctorDeptColumn, record.departmentId },
        };

        QString error;
        if (savePlainRecord(m_doctorModel, values, 3, QString(), row, &error)) {
            selectRecordById(m_doctorModel, m_doctorProxy, ui->doctorView, record.id);
            logEvent(tr("修改医生：%1").arg(record.name));
            statusBar()->showMessage(tr("已保存医生“%1”的修改").arg(record.name), 4000);
            return;
        }
        QMessageBox::warning(&dialog, tr("修改医生"), error);
    }
}

void MainWindow::addDepartment()
{
    DepartmentDialog dialog(this);
    dialog.setWindowTitle(tr("添加科室信息"));
    dialog.setRecord(DepartmentRecord());

    while (dialog.exec() == QDialog::Accepted) {
        const DepartmentRecord record = dialog.record();
        const ColumnValue values[] = { { kDeptNameColumn, record.name } };

        QString error;
        const QString newId = Database::instance().nextId(QStringLiteral("Department"),
                                                          QStringLiteral("D"), 2);
        if (savePlainRecord(m_deptModel, values, 1, newId, -1, &error)) {
            selectRecordById(m_deptModel, m_deptProxy, ui->deptView, newId);
            logEvent(tr("新增科室：%1").arg(record.name));
            statusBar()->showMessage(tr("已添加科室“%1”").arg(record.name), 4000);
            return;
        }
        QMessageBox::warning(&dialog, tr("添加科室"), error);
    }
}

void MainWindow::editDepartment()
{
    const QModelIndexList selected = ui->deptView->selectionModel()->selectedRows();
    if (selected.isEmpty()) {
        QMessageBox::information(this, tr("修改"), tr("请先在表格中选中要修改的一行。"));
        return;
    }

    const int row = m_deptProxy->mapToSource(selected.first()).row();
    DepartmentDialog dialog(this);
    dialog.setWindowTitle(tr("修改科室信息"));
    dialog.setRecord(readDepartmentRecord(m_deptModel, row));

    while (dialog.exec() == QDialog::Accepted) {
        const DepartmentRecord record = dialog.record();
        const ColumnValue values[] = { { kDeptNameColumn, record.name } };

        QString error;
        if (savePlainRecord(m_deptModel, values, 1, QString(), row, &error)) {
            selectRecordById(m_deptModel, m_deptProxy, ui->deptView, record.id);
            logEvent(tr("修改科室：%1").arg(record.name));
            statusBar()->showMessage(tr("已保存科室“%1”的修改").arg(record.name), 4000);
            return;
        }
        QMessageBox::warning(&dialog, tr("修改科室"), error);
    }
}

void MainWindow::onRefresh()
{
    QSqlTableModel *model = currentModel();
    if (model) {
        model->select();
        statusBar()->showMessage(tr("数据已刷新"), 2000);
    }
}

void MainWindow::logEvent(const QString &event)
{
    QSqlQuery query(Database::instance().database());
    query.prepare(QStringLiteral("INSERT INTO History (ID, USER_ID, EVENT, TIMESTAMP) VALUES (?,?,?,?)"));
    query.addBindValue(Database::instance().nextId(QStringLiteral("History"),
                                                   QStringLiteral("H"), 4));
    query.addBindValue(m_userId);
    query.addBindValue(event);
    query.addBindValue(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    query.exec();
}

void MainWindow::onAbout()
{
    QMessageBox::about(this, tr("关于"),
                       tr("<h3>医院诊疗信息管理系统</h3>"
                          "<p>数据库：SQLite</p>"));
}
