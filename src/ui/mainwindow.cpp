#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "planview.h"
#include "buildingitem.h"
#include "catalogtree.h"

#include <QDialog>
#include <QDockWidget>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMap>
#include <QMenuBar>
#include <QStatusBar>
#include <QToolBar>
#include <QTreeWidget>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    setWindowTitle("SatisPlannin'tory");
    resize(1200, 800);

    m_catalog.load(":/buildings");

    auto *view = new PlanView(this);
    setCentralWidget(view);
    m_view = view;

    createInterface();

    // Place a dropped building centered on the cursor
    connect(view, &PlanView::buildingDropped, this,
            [this, view](const QString &typeId, const QPointF &position) {
                if (const BuildingType *type = m_catalog.find(typeId)) {
                    const QPointF halfSize(type->width / 2, type->length / 2);
                    view->addBuilding(*type, position - halfSize);
                }
            });
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::createInterface()
{
    // Menus (File and Help are still empty)
    menuBar()->addMenu(tr("File"));
    QMenu *editMenu = menuBar()->addMenu(tr("Edit"));
    editMenu->addMenu(m_view->rotateMenu());
    editMenu->addSeparator();
    editMenu->addAction(m_view->deleteSelectionAction());
    QMenu *viewMenu = menuBar()->addMenu(tr("View"));
    menuBar()->addMenu(tr("Help"));

    // Catalog panel, buildings grouped by category
    auto *dock = new QDockWidget(tr("Catalog"), this);
    auto *panel = new QWidget(dock);
    auto *search = new QLineEdit(panel);
    search->setPlaceholderText(tr("Search..."));
    search->setClearButtonEnabled(true);
    auto *tree = new CatalogTree(panel);
    tree->setHeaderHidden(true);
    tree->setIconSize(QSize(48, 48));

    QMap<QString, QTreeWidgetItem *> categories;
    const QList<BuildingType> types = m_catalog.types();
    for (const BuildingType &type : types) {
        QTreeWidgetItem *&category = categories[type.category];
        if (!category) {
            const QString categoryName = type.category == QStringLiteral("logistics")
                                             ? tr("Logistics")
                                             : type.category;
            category = new QTreeWidgetItem(tree, {categoryName});
            category->setFlags(category->flags() & ~Qt::ItemIsDragEnabled);
        }

        auto *entry = new QTreeWidgetItem(category, {type.name});
        entry->setData(0, Qt::UserRole, type.id); // sent by drag and drop

        const QString texture = BuildingItem::texturePath(type.id);
        if (QFile::exists(texture))
            entry->setIcon(0, QIcon(texture));
    }
    tree->expandAll();

    // A single click on a category opens or closes it
    tree->setExpandsOnDoubleClick(false);
    connect(tree, &QTreeWidget::itemClicked, tree, [](QTreeWidgetItem *item) {
        if (!item->parent())
            item->setExpanded(!item->isExpanded());
    });

    // Live filtering on building and category names
    static constexpr int kWasExpandedRole = Qt::UserRole + 1;
    connect(search, &QLineEdit::textChanged, tree,
            [tree, searching = false](const QString &text) mutable {
                for (int i = 0; i < tree->topLevelItemCount(); ++i) {
                    QTreeWidgetItem *category = tree->topLevelItem(i);
                    // Remember which categories were open before the search started
                    if (!searching)
                        category->setData(0, kWasExpandedRole, category->isExpanded());

                    const bool categoryMatches = category->text(0).contains(text, Qt::CaseInsensitive);
                    bool hasMatch = false;
                    for (int j = 0; j < category->childCount(); ++j) {
                        QTreeWidgetItem *entry = category->child(j);
                        const bool matches = categoryMatches
                                             || entry->text(0).contains(text, Qt::CaseInsensitive);
                        entry->setHidden(!matches);
                        hasMatch = hasMatch || matches;
                    }
                    category->setHidden(!hasMatch);
                    category->setExpanded(!text.isEmpty()
                                          || category->data(0, kWasExpandedRole).toBool());
                }
                searching = !text.isEmpty();
            });

    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->addWidget(search);
    layout->addWidget(tree);
    dock->setWidget(panel);
    addDockWidget(Qt::LeftDockWidgetArea, dock);

    // This action stays in sync with the panel visibility
    QAction *toggleCatalog = dock->toggleViewAction();
    toggleCatalog->setIcon(QIcon(":/icons/tools/catalog_icon.png"));
    viewMenu->addAction(toggleCatalog);

    QToolBar *toolBar = addToolBar(tr("Tools"));
    toolBar->setIconSize(QSize(48, 48));
    toolBar->setMovable(false);
    toolBar->addAction(toggleCatalog);

    // Belt drawing tool, stays pressed while active
    QAction *drawBeltAction = toolBar->addAction(QIcon(":/icons/tools/draw_belt_icon.png"),
                                                 tr("Draw belt"));
    drawBeltAction->setCheckable(true);
    connect(drawBeltAction, &QAction::toggled, m_view, &PlanView::setDrawBeltMode);
    connect(m_view, &PlanView::drawBeltCancelled, drawBeltAction,
            [drawBeltAction] { drawBeltAction->setChecked(false); });


    QAction *verifyAction = toolBar->addAction(QIcon(":/icons/tools/verify_icon.png"), tr("Verify"));
    connect(verifyAction, &QAction::triggered, this, &MainWindow::runVerification);

    // Cursor position, on the right side of the status bar
    const QString noPosition = QStringLiteral("X: -  Y: -");
    auto *cursorLabel = new QLabel(noPosition, this);
    statusBar()->addPermanentWidget(cursorLabel);
    connect(m_view, &PlanView::cursorMoved, cursorLabel, [cursorLabel](const QPointF &position) {
        cursorLabel->setText(QStringLiteral("X: %1  Y: %2")
                                 .arg(qRound(position.x()))
                                 .arg(qRound(position.y())));
    });
    connect(m_view, &PlanView::cursorLeft, cursorLabel,
            [cursorLabel, noPosition] { cursorLabel->setText(noPosition); });
}

void MainWindow::runVerification()
{
    if (!m_verifyDialog) {
        m_verifyDialog = new QDialog(this);
        m_verifyDialog->setWindowTitle(tr("Verification"));
        m_verifyDialog->resize(500, 300);

        m_issueList = new QListWidget(m_verifyDialog);
        auto *layout = new QVBoxLayout(m_verifyDialog);
        layout->addWidget(m_issueList);

        connect(m_issueList, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
            const int row = m_issueList->row(item);
            if (row < m_issues.size()) // the "No errors found" line has no issue
                m_view->showIssue(m_issues.at(row));
        });
    }

    m_issues = m_view->verify();
    m_issueList->clear();
    for (const PlanIssue &issue : std::as_const(m_issues))
        m_issueList->addItem(issue.message);
    if (m_issues.isEmpty())
        m_issueList->addItem(tr("No errors found"));

    // Non modal, the plan stays usable while the window is open
    m_verifyDialog->show();
    m_verifyDialog->raise();
    m_verifyDialog->activateWindow();
}
