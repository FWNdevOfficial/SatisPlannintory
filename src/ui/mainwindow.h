#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "buildingcatalog.h"
#include "itemcatalog.h"
#include "recipecatalog.h"
#include "planview.h"
#include "simulationworld.h"

#include <QMainWindow>

class QCloseEvent;
class QComboBox;
class QDialog;
class QDoubleSpinBox;
class QLabel;
class QListWidget;
class QDockWidget;
class QGroupBox;
class SimulationClock;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    void createInterface();
    void createPropertiesPanel();
    void refreshProperties();
    void runVerification();
    // Verifies the plan first, then opens the controller if it is clean
    void runSimulation();
    void createSimulationDialog();
    void rebuildSimulationWorld();
    void syncSimulationWorld();

    Ui::MainWindow *ui;
    BuildingCatalog m_catalog;
    RecipeCatalog m_recipeCatalog;
    ItemCatalog m_itemCatalog;
    PlanView *m_view = nullptr;
    QDockWidget *m_propertiesDock = nullptr;
    QDockWidget *m_catalogDock = nullptr;
    QDoubleSpinBox *m_posX = nullptr;
    QDoubleSpinBox *m_posY = nullptr;
    QComboBox *m_recipeCombo = nullptr;
    QDoubleSpinBox *m_clockSpin = nullptr;
    QComboBox *m_nodeTierCombo = nullptr;
    QComboBox *m_extractorTypeCombo = nullptr;
    QComboBox *m_nodePurityCombo = nullptr;
    QGroupBox *m_nodeGroup = nullptr;
    QLabel *m_powerUsageLabel = nullptr;
    QLabel *m_selectionLabel = nullptr;
    QLabel *m_recipeInputsLabel = nullptr;
    QLabel *m_recipeOutputsLabel = nullptr;
    QLabel *m_clockTimeLabel = nullptr;
    QLabel *m_throughputInputsLabel = nullptr;
    QLabel *m_throughputOutputsLabel = nullptr;
    bool m_updatingProperties = false;

    QDialog *m_verifyDialog = nullptr;
    QListWidget *m_issueList = nullptr;
    QList<PlanIssue> m_issues;

    QDialog *m_simulationDialog = nullptr;
    SimulationClock *m_simulationClock = nullptr;
    SimulationWorld m_simulationWorld;
};

#endif // MAINWINDOW_H
