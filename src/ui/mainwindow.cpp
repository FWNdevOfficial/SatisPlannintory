#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "planview.h"
#include "buildingitem.h"
#include "catalogtree.h"

#include <QAction>
#include <QActionGroup>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialog>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFormLayout>
#include <QGroupBox>
#include <QGraphicsScene>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMap>
#include <QMenuBar>
#include <QSettings>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QStringList>
#include <QToolBar>
#include <QTreeWidget>
#include <QToolButton>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    setWindowTitle("SatisPlannin'tory");
    resize(1200, 800);

    m_catalog.load(":/buildings");
    m_recipeCatalog.load(":/recipes");

    auto *view = new PlanView(this);
    setCentralWidget(view);
    m_view = view;

    createInterface();

    connect(view, &PlanView::buildingDropped, this,
            [this, view](const QString &typeId, const QPointF &position) {
                if (const BuildingType *type = m_catalog.find(typeId)) {
                    const QPointF halfSize(type->width / 2, type->length / 2);
                    updateBuildingHoverDetails(view->addBuilding(*type, position - halfSize));
                }
            });
    connect(view->scene(), &QGraphicsScene::selectionChanged,
            this, &MainWindow::refreshProperties);
    connect(view, &PlanView::buildingPropertiesChanged,
            this, &MainWindow::refreshProperties);
    connect(view, &PlanView::showBuildingPropertiesRequested, this, [this] {
        refreshProperties();
        m_propertiesDock->show();
        m_propertiesDock->raise();
        if (m_propertiesDock->isFloating())
            m_propertiesDock->activateWindow();
    });
}

MainWindow::~MainWindow()
{
    // Prevent child widgets / the graphics scene from calling MainWindow
    // while its derived destructor is already running.
    if (m_view) {
        disconnect(m_view, nullptr, this, nullptr);
        if (m_view->scene())
            disconnect(m_view->scene(), nullptr, this, nullptr);
    }

    delete ui;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    QSettings settings("FWNdevOfficial", "SatisPlannintory");
    settings.setValue("window/state", saveState(1));
    settings.setValue("window/geometry", saveGeometry());
    QMainWindow::closeEvent(event);
}

void MainWindow::createInterface()
{
    menuBar()->addMenu(tr("File"));
    QMenu *editMenu = menuBar()->addMenu(tr("Edit"));
    editMenu->addMenu(m_view->rotateMenu());
    editMenu->addSeparator();
    editMenu->addAction(m_view->deleteSelectionAction());
    QMenu *viewMenu = menuBar()->addMenu(tr("View"));
    menuBar()->addMenu(tr("Help"));

    auto *dock = new QDockWidget(tr("Catalog"), this);
    dock->setObjectName("catalogDock");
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
            category = new QTreeWidgetItem(tree, {type.category});
            category->setFlags(category->flags() & ~Qt::ItemIsDragEnabled);
        }

        auto *entry = new QTreeWidgetItem(category, {type.name});
        entry->setData(0, Qt::UserRole, type.id);

        const QString texture = BuildingItem::texturePath(type.id);
        if (QFile::exists(texture))
            entry->setIcon(0, QIcon(texture));
    }
    tree->expandAll();

    tree->setExpandsOnDoubleClick(false);
    connect(tree, &QTreeWidget::itemClicked, tree, [](QTreeWidgetItem *item) {
        if (!item->parent())
            item->setExpanded(!item->isExpanded());
    });

    static constexpr int kWasExpandedRole = Qt::UserRole + 1;
    connect(search, &QLineEdit::textChanged, tree,
            [tree, searching = false](const QString &text) mutable {
                for (int i = 0; i < tree->topLevelItemCount(); ++i) {
                    QTreeWidgetItem *category = tree->topLevelItem(i);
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

    QAction *toggleCatalog = dock->toggleViewAction();
    toggleCatalog->setIcon(QIcon(":/icons/tools/catalog_icon.png"));
    viewMenu->addAction(toggleCatalog);

    createPropertiesPanel();
    viewMenu->addAction(m_propertiesDock->toggleViewAction());

    QToolBar *toolBar = addToolBar(tr("Tools"));
    toolBar->setObjectName("mainToolBar");
    toolBar->setIconSize(QSize(48, 48));
    toolBar->setMovable(false);
    toolBar->addAction(toggleCatalog);

    QAction *drawBeltAction = toolBar->addAction(QIcon(":/icons/tools/draw_belt_icon.png"),
                                                 tr("Draw belt"));
    drawBeltAction->setCheckable(true);
    connect(drawBeltAction, &QAction::toggled, m_view, &PlanView::setDrawBeltMode);
    connect(m_view, &PlanView::drawBeltCancelled, this,
            [drawBeltAction] { drawBeltAction->setChecked(false); });

    // Right-clicking the belt tool selects the tier used by subsequent belts.
    QSettings beltSettings("FWNdevOfficial", "SatisPlannintory");
    const int savedBeltTier = qBound(1, beltSettings.value("belts/tier", 1).toInt(), 6);
    m_view->setBeltTier(savedBeltTier);

    auto *beltButton = qobject_cast<QToolButton *>(toolBar->widgetForAction(drawBeltAction));
    if (beltButton) {
        beltButton->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(beltButton, &QWidget::customContextMenuRequested, this,
                [this, beltButton] (const QPoint &position) {
                    static constexpr int capacities[] = {60, 120, 270, 480, 720, 1200};
                    QMenu menu(this);
                    auto *tiers = new QActionGroup(&menu);
                    tiers->setExclusive(true);
                    for (int tier = 1; tier <= 6; ++tier) {
                        QAction *action = menu.addAction(
                            QStringLiteral("MK %1 — %2/min").arg(tier).arg(capacities[tier - 1]));
                        action->setCheckable(true);
                        action->setChecked(m_view->beltTier() == tier);
                        tiers->addAction(action);
                        connect(action, &QAction::triggered, this, [this, tier] {
                            m_view->setBeltTier(tier);
                            QSettings settings("FWNdevOfficial", "SatisPlannintory");
                            settings.setValue("belts/tier", tier);
                            settings.sync();
                        });
                    }
                    menu.exec(beltButton->mapToGlobal(position));
                });
    }

    QAction *verifyAction = toolBar->addAction(QIcon(":/icons/tools/verify_icon.png"), tr("Verify"));
    connect(verifyAction, &QAction::triggered, this, &MainWindow::runVerification);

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

    QSettings settings("FWNdevOfficial", "SatisPlannintory");
    if (settings.contains("window/state"))
        restoreState(settings.value("window/state").toByteArray(), 1);
    else
        m_propertiesDock->setFloating(true);
    if (settings.contains("window/geometry"))
        restoreGeometry(settings.value("window/geometry").toByteArray());

    refreshProperties();
}

void MainWindow::createPropertiesPanel()
{
    m_propertiesDock = new QDockWidget(tr("Properties"), this);
    m_propertiesDock->setObjectName("machinePropertiesDock");
    m_propertiesDock->setAllowedAreas(Qt::AllDockWidgetAreas);
    m_propertiesDock->setFeatures(QDockWidget::DockWidgetMovable
                                  | QDockWidget::DockWidgetFloatable
                                  | QDockWidget::DockWidgetClosable);

    auto *panel = new QWidget(m_propertiesDock);
    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(10, 10, 10, 10);

    m_selectionLabel = new QLabel(tr("Select a machine to edit its properties."), panel);
    m_selectionLabel->setWordWrap(true);
    layout->addWidget(m_selectionLabel);

    auto *globalGroup = new QGroupBox(tr("Global"), panel);
    auto *globalForm = new QFormLayout(globalGroup);
    m_posX = new QDoubleSpinBox(globalGroup);
    m_posY = new QDoubleSpinBox(globalGroup);
    for (QDoubleSpinBox *spin : {m_posX, m_posY}) {
        spin->setRange(-2000.0, 2000.0);
        spin->setDecimals(1);
        spin->setSuffix(tr(" m"));
        spin->setKeyboardTracking(false);
    }
    globalForm->addRow(tr("Pos X"), m_posX);
    globalForm->addRow(tr("Pos Y"), m_posY);
    layout->addWidget(globalGroup);

    auto *productionGroup = new QGroupBox(tr("Production"), panel);
    auto *productionForm = new QFormLayout(productionGroup);
    m_recipeCombo = new QComboBox(productionGroup);
    m_recipeCombo->setMinimumWidth(180);
    m_clockSpin = new QDoubleSpinBox(productionGroup);
    m_clockSpin->setRange(0.1, 250.0);
    m_clockSpin->setDecimals(1);
    m_clockSpin->setSingleStep(1.0);
    m_clockSpin->setSuffix(" %");
    m_clockSpin->setKeyboardTracking(false);
    productionForm->addRow(tr("Recipe"), m_recipeCombo);
    productionForm->addRow(tr("Clock"), m_clockSpin);
    layout->addWidget(productionGroup);

    auto *recipeDetailsGroup = new QGroupBox(tr("Recipe details"), panel);
    auto *recipeDetailsLayout = new QFormLayout(recipeDetailsGroup);
    m_recipeInputsLabel = new QLabel(tr("-"), recipeDetailsGroup);
    m_recipeOutputsLabel = new QLabel(tr("-"), recipeDetailsGroup);
    m_clockTimeLabel = new QLabel(tr("-"), recipeDetailsGroup);
    m_recipeInputsLabel->setWordWrap(true);
    m_recipeOutputsLabel->setWordWrap(true);
    recipeDetailsLayout->addRow(tr("Inputs"), m_recipeInputsLabel);
    recipeDetailsLayout->addRow(tr("Outputs"), m_recipeOutputsLabel);
    recipeDetailsLayout->addRow(tr("Clock time"), m_clockTimeLabel);
    layout->addWidget(recipeDetailsGroup);

    auto *throughputGroup = new QGroupBox(tr("Throughput"), panel);
    auto *throughputLayout = new QFormLayout(throughputGroup);
    m_throughputInputsLabel = new QLabel(tr("-"), throughputGroup);
    m_throughputOutputsLabel = new QLabel(tr("-"), throughputGroup);
    m_throughputInputsLabel->setWordWrap(true);
    m_throughputOutputsLabel->setWordWrap(true);
    throughputLayout->addRow(tr("Inputs"), m_throughputInputsLabel);
    throughputLayout->addRow(tr("Outputs"), m_throughputOutputsLabel);
    layout->addWidget(throughputGroup);
    layout->addStretch();

    m_propertiesDock->setWidget(panel);
    addDockWidget(Qt::RightDockWidgetArea, m_propertiesDock);

    connect(m_posX, &QDoubleSpinBox::editingFinished, this, [this] {
        if (m_updatingProperties)
            return;
        if (BuildingItem *building = m_view->selectedBuilding())
            building->setPos(m_posX->value(), building->pos().y());
        refreshProperties();
    });
    connect(m_posY, &QDoubleSpinBox::editingFinished, this, [this] {
        if (m_updatingProperties)
            return;
        if (BuildingItem *building = m_view->selectedBuilding())
            building->setPos(building->pos().x(), m_posY->value());
        refreshProperties();
    });
    connect(m_recipeCombo, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this](int index) {
                if (m_updatingProperties || index < 0)
                    return;
                if (BuildingItem *building = m_view->selectedBuilding())
                    building->setRecipeId(m_recipeCombo->itemData(index).toString());
                refreshProperties();
            });
    connect(m_clockSpin, &QDoubleSpinBox::valueChanged, this, [this](double value) {
        if (m_updatingProperties)
            return;
        if (BuildingItem *building = m_view->selectedBuilding())
            building->setClock(value);
        refreshProperties();
    });
}

void MainWindow::updateBuildingHoverDetails(BuildingItem *building)
{
    if (!building)
        return;

    const QList<RecipeType> recipes = m_recipeCatalog.recipesForMachine(building->typeId());
    if (building->recipeId().isEmpty() && !recipes.isEmpty())
        building->setRecipeId(recipes.first().id);

    const RecipeType *recipe = m_recipeCatalog.find(building->recipeId());
    if (!recipe || recipe->cycleTime <= 0) {
        building->setHoverDetails(tr("No compatible recipe"));
        return;
    }

    const qreal cyclesPerMinute = 60.0 / recipe->cycleTime * (building->clock() / 100.0);
    const auto formatRates = [cyclesPerMinute](const QList<RecipeIngredient> &ingredients) {
        QStringList lines;
        for (const RecipeIngredient &ingredient : ingredients) {
            QString itemName = ingredient.id;
            itemName.replace('_', ' ');
            lines.append(QStringLiteral("%1 × %2 item/min")
                             .arg(itemName,
                                  QString::number(ingredient.quantity * cyclesPerMinute, 'f', 2)));
        }
        return lines.isEmpty() ? QStringLiteral("-") : lines.join(QStringLiteral("<br>"));
    };

    const qreal effectiveCycleTime = recipe->cycleTime * 100.0 / building->clock();
    const QString details = QStringLiteral(
        "<b>%1</b><br>Clock: %2 % · %3 s<br><br>"
        "<b>Inputs / min</b><br>%4<br><br><b>Outputs / min</b><br>%5")
        .arg(recipe->name.toHtmlEscaped(),
             QString::number(building->clock(), 'g', 6),
             QString::number(effectiveCycleTime, 'g', 6),
             formatRates(recipe->inputs),
             formatRates(recipe->outputs));
    building->setHoverDetails(details);
}

void MainWindow::refreshProperties()
{
    if (!m_view || !m_propertiesDock)
        return;

    m_updatingProperties = true;
    if (BuildingItem *selected = m_view->selectedBuilding())
        m_propertiesBuilding = selected;

    // Keep the last selected machine when the user clicks empty space.
    // Clear the cached pointer only after that machine has been removed.
    if (m_propertiesBuilding
        && !m_view->scene()->items().contains(m_propertiesBuilding))
        m_propertiesBuilding = nullptr;

    BuildingItem *building = m_propertiesBuilding;
    const bool hasBuilding = building != nullptr;

    m_posX->setEnabled(hasBuilding);
    m_posY->setEnabled(hasBuilding);
    m_recipeCombo->setEnabled(hasBuilding);
    m_clockSpin->setEnabled(hasBuilding);

    if (!building) {
        m_selectionLabel->setText(tr("Select a machine to edit its properties."));
        m_posX->setValue(0);
        m_posY->setValue(0);
        m_recipeCombo->clear();
        m_clockSpin->setValue(100.0);
        m_recipeInputsLabel->setText("-");
        m_recipeOutputsLabel->setText("-");
        m_clockTimeLabel->setText("-");
        m_throughputInputsLabel->setText("-");
        m_throughputOutputsLabel->setText("-");
        m_updatingProperties = false;
        return;
    }

    m_selectionLabel->setText(building->name());
    m_posX->setValue(building->pos().x());
    m_posY->setValue(building->pos().y());

    m_recipeCombo->clear();
    const QList<RecipeType> recipes = m_recipeCatalog.recipesForMachine(building->typeId());
    for (const RecipeType &recipe : recipes)
        m_recipeCombo->addItem(recipe.name, recipe.id);
    m_recipeCombo->setEnabled(!recipes.isEmpty());

    const int recipeIndex = m_recipeCombo->findData(building->recipeId());
    if (recipeIndex >= 0)
        m_recipeCombo->setCurrentIndex(recipeIndex);
    else if (!recipes.isEmpty())
        m_recipeCombo->setCurrentIndex(0);
    else
        m_recipeCombo->addItem(tr("No compatible recipe"));

    m_clockSpin->setValue(building->clock());

    // Keep the delayed hover card synchronized with recipe and clock changes.
    updateBuildingHoverDetails(building);

    const RecipeType *recipe = m_recipeCatalog.find(building->recipeId());
    if (!recipe || recipe->cycleTime <= 0) {
        m_recipeInputsLabel->setText("-");
        m_recipeOutputsLabel->setText("-");
        m_clockTimeLabel->setText("-");
        m_throughputInputsLabel->setText("-");
        m_throughputOutputsLabel->setText("-");
        m_updatingProperties = false;
        return;
    }

    const auto formatIngredients = [](const QList<RecipeIngredient> &ingredients) {
        QStringList lines;
        for (const RecipeIngredient &ingredient : ingredients) {
            QString itemName = ingredient.id;
            itemName.replace('_', ' ');
            lines.append(QStringLiteral("%1 × %2")
                             .arg(itemName, QString::number(ingredient.quantity, 'g', 6)));
        }
        return lines.isEmpty() ? QStringLiteral("-") : lines.join(QStringLiteral("\n"));
    };
    const auto formatThroughput = [recipe, building](const QList<RecipeIngredient> &ingredients) {
        QStringList lines;
        const qreal cyclesPerMinute = 60.0 / recipe->cycleTime
                                      * (building->clock() / 100.0);
        for (const RecipeIngredient &ingredient : ingredients) {
            const qreal rate = ingredient.quantity * cyclesPerMinute;
            QString itemName = ingredient.id;
            itemName.replace('_', ' ');
            lines.append(QStringLiteral("%1: %2 item/min")
                             .arg(itemName, QString::number(rate, 'f', 2)));
        }
        return lines.isEmpty() ? QStringLiteral("-") : lines.join(QStringLiteral("\n"));
    };

    m_recipeInputsLabel->setText(formatIngredients(recipe->inputs));
    m_recipeOutputsLabel->setText(formatIngredients(recipe->outputs));
    const qreal effectiveCycleTime = recipe->cycleTime * 100.0 / building->clock();
    m_clockTimeLabel->setText(QStringLiteral("%1 s")
                                  .arg(QString::number(effectiveCycleTime, 'g', 6)));
    m_throughputInputsLabel->setText(formatThroughput(recipe->inputs));
    m_throughputOutputsLabel->setText(formatThroughput(recipe->outputs));
    m_updatingProperties = false;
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
            if (row < m_issues.size())
                m_view->showIssue(m_issues.at(row));
        });
    }

    m_issues = m_view->verify();
    m_issueList->clear();
    for (const PlanIssue &issue : std::as_const(m_issues))
        m_issueList->addItem(issue.message);
    if (m_issues.isEmpty())
        m_issueList->addItem(tr("No errors found"));

    m_verifyDialog->show();
    m_verifyDialog->raise();
    m_verifyDialog->activateWindow();
}
