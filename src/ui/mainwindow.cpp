#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "planview.h"
#include "buildingitem.h"
#include "catalogtree.h"
#include "simulationclock.h"
#include "simulationadapter.h"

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
#include <QHBoxLayout>
#include <QGraphicsScene>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMap>
#include <QMenuBar>
#include <QPushButton>
#include <QSettings>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStatusBar>
#include <QStackedWidget>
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
    m_itemCatalog.load(":/items");

    auto *view = new PlanView(this);
    setCentralWidget(view);
    m_view = view;

    createInterface();

    connect(view, &PlanView::buildingDropped, this,
            [this, view](const QString &typeId, const QPointF &position) {
                if (const BuildingType *type = m_catalog.find(typeId)) {
                    const QPointF halfSize(type->width / 2, type->length / 2);
                    view->addBuilding(*type, position - halfSize);
                }
            });
    connect(view->scene(), &QGraphicsScene::selectionChanged, this, [this, view] {
        if (m_propertiesDock->isVisible() && !view->selectedBuilding())
            m_propertiesDock->hide();
        refreshProperties();
    });
    connect(view, &PlanView::buildingPropertiesChanged,
            this, &MainWindow::refreshProperties);
    connect(view, &PlanView::showBuildingPropertiesRequested, this, [this, view] {
        if (!view->selectedBuilding())
            return;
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
    QMenu *fileMenu = menuBar()->addMenu(tr("File"));
    fileMenu->addAction(tr("New"));
    fileMenu->addAction(tr("Load"));
    fileMenu->addSeparator();
    fileMenu->addAction(tr("Save"));
    fileMenu->addAction(tr("Save As"));
    fileMenu->addSeparator();
    fileMenu->addAction(tr("Quit"));
    QMenu *editMenu = menuBar()->addMenu(tr("Edit"));
    editMenu->addMenu(m_view->rotateMenu());
    editMenu->addSeparator();
    editMenu->addAction(m_view->deleteSelectionAction());
    editMenu->addSeparator();
    QAction *preferencesAction = editMenu->addAction(tr("Preferences"));
    connect(preferencesAction, &QAction::triggered, this, [this] {
        auto *dialog = new QDialog(this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->setWindowTitle(tr("Preferences"));
        dialog->resize(640, 420);
        dialog->setWindowModality(Qt::NonModal);

        auto *layout = new QHBoxLayout(dialog);
        auto *categories = new QListWidget(dialog);
        auto *pages = new QStackedWidget(dialog);

        const QStringList categoryNames = {
            tr("General"),
            tr("Editor"),
            tr("Simulation")
        };
        for (const QString &name : categoryNames) {
            categories->addItem(name);

            auto *page = new QWidget(pages);
            if (name == tr("Editor")) {
                auto *editorLayout = new QVBoxLayout(page);
                auto *placementGroup = new QGroupBox(tr("Placement"), page);
                auto *placementForm = new QFormLayout(placementGroup);
                auto *nudgeSizeCombo = new QComboBox(placementGroup);
                nudgeSizeCombo->addItem(tr("1 m"), 1.0);
                nudgeSizeCombo->addItem(tr("0.5 m"), 0.5);

                QSettings settings("FWNdevOfficial", "SatisPlannintory");
                const qreal savedNudgeSize = settings.value("editor/placement/nudgeSize", 1.0).toDouble();
                nudgeSizeCombo->setCurrentIndex(
                    qFuzzyCompare(savedNudgeSize, 0.5) ? 1 : 0);
                placementForm->addRow(tr("Nudge size"), nudgeSizeCombo);

                connect(nudgeSizeCombo, qOverload<int>(&QComboBox::currentIndexChanged),
                        dialog, [nudgeSizeCombo](int index) {
                            if (index < 0)
                                return;
                            QSettings settings("FWNdevOfficial", "SatisPlannintory");
                            settings.setValue("editor/placement/nudgeSize",
                                              nudgeSizeCombo->currentData().toDouble());
                            settings.sync();
                        });

                editorLayout->addWidget(placementGroup);
                editorLayout->addStretch();
            }
            pages->addWidget(page);
        }

        categories->setFixedWidth(150);
        categories->setCurrentRow(0);
        layout->addWidget(categories);
        layout->addWidget(pages, 1);

        connect(categories, &QListWidget::currentRowChanged,
                pages, &QStackedWidget::setCurrentIndex);

        dialog->show();
        dialog->raise();
        dialog->activateWindow();
    });
    QMenu *viewMenu = menuBar()->addMenu(tr("View"));
    menuBar()->addMenu(tr("Help"));

    auto *dock = new QDockWidget(tr("Catalog"), this);
    m_catalogDock = dock;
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

        const QString texture = BuildingItem::texturePath(type.texture.isEmpty() ? type.id : type.texture);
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

    QAction *drawPipeAction = toolBar->addAction(QIcon(":/icons/tools/draw_pipe_icon.png"), tr("Draw pipe"));
    drawPipeAction->setCheckable(true);
    auto *drawingTools = new QActionGroup(this);
    // Keep the tools mutually exclusive while allowing the active tool to be
    // unchecked by clicking it again.
    drawingTools->setExclusive(false);
    drawingTools->addAction(drawBeltAction);
    drawingTools->addAction(drawPipeAction);
    connect(drawBeltAction, &QAction::toggled, this, [drawPipeAction](bool checked) {
        if (checked)
            drawPipeAction->setChecked(false);
    });
    connect(drawPipeAction, &QAction::toggled, this, [drawBeltAction](bool checked) {
        if (checked)
            drawBeltAction->setChecked(false);
    });
    connect(drawPipeAction, &QAction::toggled, m_view, &PlanView::setDrawPipeMode);
    connect(m_view, &PlanView::drawPipeCancelled, this, [drawPipeAction] { drawPipeAction->setChecked(false); });
    QSettings pipeSettings("FWNdevOfficial", "SatisPlannintory");
    m_view->setPipeTier(qBound(1, pipeSettings.value("pipes/tier", 1).toInt(), 2));
    auto *pipeButton = qobject_cast<QToolButton *>(toolBar->widgetForAction(drawPipeAction));
    if (pipeButton) {
        pipeButton->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(pipeButton, &QWidget::customContextMenuRequested, this, [this, pipeButton](const QPoint &position) {
            static constexpr int capacities[] = {300, 600};
            QMenu menu(this); auto *tiers = new QActionGroup(&menu); tiers->setExclusive(true);
            for (int tier = 1; tier <= 2; ++tier) {
                QAction *action = menu.addAction(QStringLiteral("MK %1 — %2 m³/min").arg(tier).arg(capacities[tier - 1]));
                action->setCheckable(true); action->setChecked(m_view->pipeTier() == tier); tiers->addAction(action);
                connect(action, &QAction::triggered, this, [this, tier] {
                    m_view->setPipeTier(tier); QSettings settings("FWNdevOfficial", "SatisPlannintory");
                    settings.setValue("pipes/tier", tier); settings.sync();
                });
            }
            menu.exec(pipeButton->mapToGlobal(position));
        });
    }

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

    QAction *simulateAction = toolBar->addAction(QIcon(":/icons/tools/simulate_icon.png"), tr("Simulate"));
    connect(simulateAction, &QAction::triggered, this, &MainWindow::runSimulation);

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

    m_propertiesDock->setFloating(true);
    m_propertiesDock->resize(360, 520);
    refreshProperties();
    m_propertiesDock->hide();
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

    m_nodeGroup = new QGroupBox(tr("Resource node"), panel);
    auto *nodeForm = new QFormLayout(m_nodeGroup);
    m_extractorTypeCombo = new QComboBox(m_nodeGroup);
    m_extractorTypeCombo->addItem(tr("Water Extractor"), "water_extractor");
    m_extractorTypeCombo->addItem(tr("Ressource Well Extractor"), "resource_well_extractor");
    m_extractorTypeCombo->addItem(tr("Oil Extractor"), "oil_extractor");
    nodeForm->addRow(tr("Extractor type"), m_extractorTypeCombo);
    m_nodeTierCombo = new QComboBox(m_nodeGroup);
    m_nodeTierCombo->addItem("MK1", "mk1");
    m_nodeTierCombo->addItem("MK2", "mk2");
    m_nodeTierCombo->addItem("MK3", "mk3");
    m_nodePurityCombo = new QComboBox(m_nodeGroup);
    m_nodePurityCombo->addItem(tr("Impure"), "impure");
    m_nodePurityCombo->addItem(tr("Normal"), "normal");
    m_nodePurityCombo->addItem(tr("Pure"), "pure");
    nodeForm->addRow(tr("Tier"), m_nodeTierCombo);
    nodeForm->addRow(tr("Purity"), m_nodePurityCombo);
    layout->addWidget(m_nodeGroup);

    auto *powerGroup = new QGroupBox(tr("Power"), panel);
    auto *powerForm = new QFormLayout(powerGroup);
    m_powerUsageLabel = new QLabel("-", powerGroup);
    powerForm->addRow(tr("Power usage"), m_powerUsageLabel);
    layout->addWidget(powerGroup);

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
    connect(m_extractorTypeCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (m_updatingProperties || index < 0) return;
        if (BuildingItem *building = m_view->selectedBuilding())
            building->setExtractorType(m_extractorTypeCombo->itemData(index).toString());
        refreshProperties();
    });
    connect(m_nodeTierCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (m_updatingProperties || index < 0) return;
        if (BuildingItem *building = m_view->selectedBuilding())
            building->setTier(m_nodeTierCombo->itemData(index).toString());
        refreshProperties();
    });
    connect(m_nodePurityCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (m_updatingProperties || index < 0) return;
        if (BuildingItem *building = m_view->selectedBuilding())
            building->setPurity(m_nodePurityCombo->itemData(index).toString());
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

void MainWindow::refreshProperties()
{
    if (!m_view || !m_propertiesDock)
        return;

    m_updatingProperties = true;
    BuildingItem *building = m_view->selectedBuilding();
    const bool hasBuilding = building != nullptr;

    m_posX->setEnabled(hasBuilding);
    m_posY->setEnabled(hasBuilding);
    m_recipeCombo->setEnabled(hasBuilding);
    m_clockSpin->setEnabled(hasBuilding);
    const bool isOreNode = hasBuilding && building->typeId() == "ore_node";
    const bool isFluidNode = hasBuilding && building->typeId() == "fluid_node";
    m_nodeGroup->setVisible(isOreNode || isFluidNode);
    m_extractorTypeCombo->setVisible(isFluidNode);
    m_nodeTierCombo->setVisible(isOreNode);
    m_nodePurityCombo->setVisible(isOreNode || (isFluidNode && building->extractorType() != "water_extractor"));
    m_nodeTierCombo->setEnabled(isOreNode);
    m_extractorTypeCombo->setEnabled(isFluidNode);
    m_nodePurityCombo->setEnabled(isOreNode || (isFluidNode && building->extractorType() != "water_extractor"));

    if (!building) {
        m_selectionLabel->setText(tr("Select a machine to edit its properties."));
        m_posX->setValue(0);
        m_posY->setValue(0);
        m_recipeCombo->clear();
        m_clockSpin->setValue(100.0);
        m_nodeTierCombo->setCurrentIndex(0);
        m_extractorTypeCombo->setCurrentIndex(0);
        m_nodePurityCombo->setCurrentIndex(1);
        m_powerUsageLabel->setText("-");
        m_recipeInputsLabel->setText("-");
        m_recipeOutputsLabel->setText("-");
        m_clockTimeLabel->setText("-");
        m_throughputInputsLabel->setText("-");
        m_throughputOutputsLabel->setText("-");
        m_updatingProperties = false;
        return;
    }

    m_selectionLabel->setText(building->name());
    m_nodeTierCombo->setCurrentIndex(m_nodeTierCombo->findData(building->tier()));
    m_extractorTypeCombo->setCurrentIndex(m_extractorTypeCombo->findData(building->extractorType()));
    m_nodePurityCombo->setCurrentIndex(m_nodePurityCombo->findData(building->purity()));
    m_posX->setValue(building->pos().x());
    m_posY->setValue(building->pos().y());

    m_recipeCombo->clear();
    QList<RecipeType> recipes = m_recipeCatalog.recipesForMachine(building->typeId());
    if (building->typeId() == "fluid_node") {
        for (auto it = recipes.begin(); it != recipes.end();) {
            const bool isWellRecipe = it->id == "recipe_water_rwe";
            const bool isWaterExtractorRecipe = it->id == "recipe_water_we";
            if ((isWellRecipe && building->extractorType() != "resource_well_extractor")
                || (isWaterExtractorRecipe && building->extractorType() != "water_extractor")) {
                it = recipes.erase(it);
            } else {
                ++it;
            }
        }
    }
    for (const RecipeType &recipe : recipes)
        m_recipeCombo->addItem(recipe.name, recipe.id);
    m_recipeCombo->setEnabled(!recipes.isEmpty());

    // Clear a recipe left over from another extractor type. Otherwise the
    // details panel can continue displaying the previous extractor's recipe.
    if (recipes.isEmpty()) {
        building->setRecipeId(QString());
    } else if (building->recipeId().isEmpty()) {
        building->setRecipeId(recipes.first().id);
    }

    const int recipeIndex = m_recipeCombo->findData(building->recipeId());
    if (recipeIndex >= 0) {
        m_recipeCombo->setCurrentIndex(recipeIndex);
    } else if (!recipes.isEmpty()) {
        m_recipeCombo->setCurrentIndex(0);
        building->setRecipeId(recipes.first().id);
    } else {
        m_recipeCombo->addItem(tr("No compatible recipe"));
    }

    m_clockSpin->setValue(building->clock());
    if (building->typeId() == "fluid_node"
        && building->extractorType() == "resource_well_extractor") {
        m_powerUsageLabel->setText(tr("Not counted"));
    } else {
        m_powerUsageLabel->setText(QStringLiteral("%1 MW")
                                       .arg(QString::number(building->powerUsage(), 'f', 3)));
    }

    const bool isResourceNode = building->typeId() == "ore_node";
    if (isResourceNode) {
        qreal defaultMiningSpeed = 60.0;
        if (building->tier() == "mk2")
            defaultMiningSpeed = 120.0;
        else if (building->tier() == "mk3")
            defaultMiningSpeed = 240.0;

        qreal purityModifier = 1.0;
        if (building->purity() == "impure")
            purityModifier = 0.5;
        else if (building->purity() == "pure")
            purityModifier = 2.0;

        const qreal miningSpeed = purityModifier
                                  * (building->clock() / 100.0)
                                  * defaultMiningSpeed;
        m_recipeInputsLabel->setText("-");
        m_recipeOutputsLabel->setText("-");
        const qreal extractionCycleTime = miningSpeed > 0.0 ? 60.0 / miningSpeed : 0.0;
        m_clockTimeLabel->setText(
            extractionCycleTime > 0.0
                ? QStringLiteral("%1 s").arg(QString::number(extractionCycleTime, 'g', 6))
                : QStringLiteral("-"));
        m_throughputInputsLabel->setText("-");
        m_throughputOutputsLabel->setText(
            QStringLiteral("%1/min").arg(QString::number(miningSpeed, 'f', 2)));
        m_updatingProperties = false;
        return;
    }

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
        qreal purityModifier = 1.0;
        if (building->typeId() == "fluid_node"
            && building->extractorType() == "resource_well_extractor") {
            if (building->purity() == "impure")
                purityModifier = 0.5;
            else if (building->purity() == "pure")
                purityModifier = 2.0;
        }
        const qreal cyclesPerMinute = 60.0 / recipe->cycleTime
                                      * (building->clock() / 100.0)
                                      * purityModifier;
        for (const RecipeIngredient &ingredient : ingredients) {
            const qreal rate = ingredient.quantity * cyclesPerMinute;
            QString itemName = ingredient.id;
            itemName.replace('_', ' ');
            lines.append(QStringLiteral("%1: %2/min")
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

void MainWindow::runSimulation()
{
    // Errors block the simulation: show them in the verification window
    if (!m_view->verify().isEmpty()) {
        if (m_simulationDialog) {
            m_simulationClock->pause();
            m_simulationDialog->hide();
        }
        runVerification();
        return;
    }

    // The plan is clean, an older error list would be misleading
    if (m_verifyDialog)
        m_verifyDialog->hide();

    if (!m_simulationDialog)
        createSimulationDialog();

    // Non modal, the plan stays usable while the window is open
    m_simulationDialog->show();
    m_simulationDialog->raise();
    m_simulationDialog->activateWindow();
}

void MainWindow::createSimulationDialog()
{
    m_simulationDialog = new QDialog(this);
    m_simulationDialog->setWindowTitle(tr("Simulation Controller"));
    m_simulationDialog->resize(400, 200);
    m_simulationClock = new SimulationClock(this);

    auto *group = new QGroupBox(tr("Controller"), m_simulationDialog);

    auto *speed = new QSpinBox(group);
    speed->setRange(SimulationClock::kMinTickSpeed, SimulationClock::kMaxTickSpeed);
    speed->setValue(m_simulationClock->tickSpeed());
    speed->setSuffix(tr(" ticks/s"));
    speed->setKeyboardTracking(false); // apply once the number is fully typed
    auto *form = new QFormLayout;
    form->addRow(tr("Tick speed"), speed);

    const auto makeButton = [group](const QString &text) {
        auto *button = new QPushButton(text, group);
        button->setAutoDefault(false); // Enter in the speed field must not click it
        return button;
    };
    QPushButton *pauseButton = makeButton(tr("Pause"));
    QPushButton *startButton = makeButton(tr("Start"));
    QPushButton *backwardButton = makeButton(tr("Backward one tick"));
    QPushButton *forwardButton = makeButton(tr("Forward one tick"));

    auto *playRow = new QHBoxLayout;
    playRow->addWidget(pauseButton);
    playRow->addWidget(startButton);
    auto *stepRow = new QHBoxLayout;
    stepRow->addWidget(backwardButton);
    stepRow->addWidget(forwardButton);

    auto *status = new QLabel(group);

    auto *groupLayout = new QVBoxLayout(group);
    groupLayout->addLayout(form);
    groupLayout->addLayout(playRow);
    groupLayout->addLayout(stepRow);
    groupLayout->addWidget(status);

    auto *layout = new QVBoxLayout(m_simulationDialog);
    layout->addWidget(group);
    layout->addStretch();

    SimulationClock *clock = m_simulationClock;
    connect(speed, &QSpinBox::valueChanged, clock, &SimulationClock::setTickSpeed);
    connect(startButton, &QPushButton::clicked, this, [this, clock] {
        if (clock->state() == SimulationClock::State::Stopped) {
            rebuildSimulationWorld();
            clock->start();
        } else {
            clock->stop();
        }
    });
    connect(pauseButton, &QPushButton::clicked, clock, [clock] {
        if (clock->state() == SimulationClock::State::Paused)
            clock->resume();
        else
            clock->pause();
    });
    connect(forwardButton, &QPushButton::clicked, clock, &SimulationClock::stepForward);
    connect(backwardButton, &QPushButton::clicked, clock, &SimulationClock::stepBackward);

    // Keeps the labels and the enabled buttons in line with the clock
    const auto refresh = [this, clock, pauseButton, startButton, backwardButton,
                          forwardButton, status] {
        const bool stopped = clock->state() == SimulationClock::State::Stopped;
        const bool paused = clock->state() == SimulationClock::State::Paused;
        startButton->setText(stopped ? tr("Start") : tr("Stop"));
        pauseButton->setText(paused ? tr("Resume") : tr("Pause"));
        pauseButton->setEnabled(!stopped);
        forwardButton->setEnabled(paused);
        backwardButton->setEnabled(paused && clock->tick() > 0);
        status->setText(tr("Tick: %1    Game time: %2 s    Nodes: %3")
                            .arg(clock->tick())
                            .arg(clock->gameSeconds(), 0, 'f', 2)
                            .arg(m_simulationWorld.nodeCount()));
    };
    connect(clock, &SimulationClock::changed, m_simulationDialog, refresh);
    connect(clock, &SimulationClock::changed, this, [this, clock] {
        syncSimulationWorld();
        const bool editingEnabled = clock->state() == SimulationClock::State::Stopped;
        m_view->setEditingEnabled(editingEnabled);
        if (m_catalogDock) m_catalogDock->setEnabled(editingEnabled);
        if (m_propertiesDock) m_propertiesDock->setEnabled(editingEnabled);
    });
    refresh();

    // Closing the window must not leave the simulation running unseen
    connect(m_simulationDialog, &QDialog::finished, clock, &SimulationClock::pause);
}

void MainWindow::rebuildSimulationWorld()
{
    QList<BuildingItem *> buildings;
    for (QGraphicsItem *item : m_view->scene()->items()) {
        if (auto *building = dynamic_cast<BuildingItem *>(item))
            buildings.append(building);
    }

    m_simulationWorld.clear();
    const QList<SimulationMachineConfig> machines =
        SimulationAdapter::createMachines(buildings, m_recipeCatalog, m_itemCatalog);
    for (const SimulationMachineConfig &config : machines)
        m_simulationWorld.addMachine(config);
}

void MainWindow::syncSimulationWorld()
{
    if (!m_simulationClock)
        return;

    if (m_simulationClock->state() == SimulationClock::State::Stopped) {
        m_simulationWorld.reset();
        return;
    }

    while (m_simulationWorld.tick() < m_simulationClock->tick())
        m_simulationWorld.stepForward();
    while (m_simulationWorld.tick() > m_simulationClock->tick())
        m_simulationWorld.stepBackward();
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
