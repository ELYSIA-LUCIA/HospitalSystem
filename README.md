# 实验三 · 医院诊疗信息管理系统

东莞理工学院《Qt 应用程序开发》实验三的完整工程：**Qt SQL + Model/View + QStackedWidget**，
用 QSQLITE 驱动实现一个带登录、患者/医生/科室管理、操作记录和通用查询的多页面应用。

## 一、运行环境

| 项目 | 版本 |
| --- | --- |
| Qt | 6.12.0（MinGW 64-bit，自带 QSQLITE 驱动） |
| 编译器 | MinGW GCC 13.1.0 |
| 构建方式 | qmake（`hospital.pro`） |
| 数据库 | SQLite 3（文件 `clinic.db`，随程序自动创建） |

## 二、打开与运行

1. 用 Qt Creator 打开 `hospital.pro`，选择套件 `Desktop Qt 6.12.0 MinGW 64-bit`；
2. `Ctrl+R` 构建并运行；
3. 首次运行会在 exe 同目录自动生成 `clinic.db` 并写入建表语句与示例数据。

> 工程路径保持全英文，避免 uic/moc 在中文路径下报错。

**默认账号**

| 账号 | 密码 | 姓名 |
| --- | --- | --- |
| `admin` | `123456` | 系统管理员 |
| `doctor01` | `123456` | 张伟 |

登录页也可以点“注册”新建用户（用户名不能重复，密码至少 6 位）。

## 三、数据库说明

### 3.1 表结构

| 表 | 字段 |
| --- | --- |
| `User` | ID, FULLNAME, USERNAME, PASSWORD |
| `Patient` | ID, ID_CARD, NAME, SEX, DOB, HEIGHT, WEIGHT, MOBILEPHONE, AGE, CREATEDTIMESTAMP |
| `Doctor` | ID, EMPLOYEENO, NAME, DEPARTMENT_ID（外键 → Department.ID） |
| `Department` | ID, NAME |
| `History` | ID, USER_ID（外键 → User.ID）, EVENT, TIMESTAMP |

`SEX` 用整数存：1 = 男，2 = 女，界面上由代理和数据模型负责转换。

### 3.2 用 Navicat 查看

Navicat 支持 SQLite：新建连接 → 选 SQLite → 数据库文件指向 exe 目录下的 `clinic.db`，
即可看到上面的五张表和示例数据，也可以直接在里面改数据验证刷新效果。

### 3.3 自定义数据库位置

在 exe 同目录新建 `dbconfig.ini`：

```ini
[database]
path=clinic.db
```

`path` 可以写相对路径（相对 exe）或绝对路径。
把它改成一个不存在的目录（例如 `Z:/nope/clinic.db`），再启动程序，
就会看到“数据库连接失败”的明确提示 —— 这是实验要求里的异常场景之一。

## 四、文件说明

| 文件 | 作用 |
| --- | --- |
| `hospital.pro` | qmake 工程文件（`QT += sql`） |
| `main.cpp` | 入口：连数据库 → 登录 → 主窗口 |
| `database.h/.cpp` | 数据库单例：连接、建表、初始数据、连接失败信息 |
| `login.ui/.h/.cpp` | 登录对话框 + 代码搭建的注册对话框 |
| `mainwindow.ui/.h/.cpp` | 主窗口：QStackedWidget 六个页面、代码添加的工具栏、Model/View 绑定 |
| `patientmodel.h/.cpp` | 患者表模型：性别显示、中文表头、字段校验 |
| `delegates.h/.cpp` | 三个自定义代理：性别下拉、日期选择、科室下拉的编辑器 |
| `recorddialogs.h/.cpp` | 三个录入对话框：患者、医生、科室（表格本身不可编辑） |

## 五、功能与实验要求的对应

| 实验要求 | 实现位置 |
| --- | --- |
| MVC 分离 | `PatientModel`（模型）+ `QTableView`（视图）+ `MainWindow` 槽函数（控制） |
| 用户登录检测 | `LoginDialog::tryLogin()`，错误 3 次自动退出 |
| 患者列表 / 查询 / 增删改 | 主窗口工具栏 + `QSortFilterProxyModel` 过滤；“添加/修改”在独立对话框里录入，保存时 `submitAll()` 写库 |
| 学号姓名 | 状态栏右下角 |
| 医生 / 科室管理（选做） | `pageDoctor` / `pageDept`，共用同一套增删改按钮和对话框 |
| 操作记录（选做） | `History` 表 + “操作记录”页，登录、增删改都会写一条 |
| 自定义代理 | `SexDelegate` / `DateDelegate` / `DepartmentDelegate`，给表格提供下拉、日期编辑器 |
| 代码化工具栏 | `MainWindow::setupToolBar()`，用 `addWidget()` 塞入 QComboBox/QLineEdit/QPushButton |
| QSqlQuery 通用查询 | “通用查询”页，选表 + 写条件 + 执行 |
| 连接失败提示 | `main.cpp` 启动时 `QMessageBox::critical`，内容含具体错误 |
| 新增字段校验 | 对话框里先查必填项，`PatientModel::setData()` 再做字段级校验 |
| 删除确认 | `MainWindow::onDeleteRecord()` 里的 `QMessageBox::question` |
| 查询无结果 | `applySearch()` 里状态栏提示“未找到匹配…的记录” |

## 六、建议的测试用例

| 场景 | 操作 | 预期 |
| --- | --- | --- |
| 登录失败 | 用户名 `admin`、密码 `000000` | 红色提示“用户名或密码错误（第 1 次…）” |
| 表格不可编辑 | 双击表格单元格 | 只选中整行，不会进入编辑状态 |
| 新增缺字段 | 点“添加”后不填姓名直接点对话框的“保存” | 提示“姓名不能为空”，对话框不会关 |
| 手机号格式 | 对话框里手机号输入 `138` 再保存 | 提示“手机号应为 11 位数字”，对话框不会关 |
| 删除确认 | 选中一行点“删除” | 先弹确认框，选“否”不删除 |
| 查询无结果 | 搜索框输入 `不存在的人` | 表格为空 + 状态栏提示未找到 |
| 连接失败 | 把 `dbconfig.ini` 的 path 改成无效路径 | 启动即弹“数据库连接失败” |
| 修改后刷新 | 选中一行点“修改”，在对话框里改名保存，再点“刷新” | 表格显示修改后的值（数据已落库） |

## 七、说明

- 模板参考的是 MySQL 风格的建表语句，本工程用 **SQLite** 实现：Qt 6 自带 `QSQLITE` 驱动，
  免安装、免配置，Navicat 同样可以打开和设计表结构；表名、字段名与模板一致。
- 如果要在本机改用 MySQL，需要自行编译 `qsqlmysql` 驱动并修改 `Database::open()` 里的
  驱动名与连接参数，其余代码不用动。
