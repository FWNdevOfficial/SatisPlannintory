#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "buildingcatalog.h"
#include "recipecatalog.h"
#include "planview.h"

#include <QMainWindow>

class QDialog;
class QListWidget;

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

private:
    void createInterface();
    void runVerification();

    Ui::MainWindow *ui;
    BuildingCatalog m_catalog;
    RecipeCatalog m_recipeCatalog;
    PlanView *m_view = nullptr;

    // Verification window, created on first use
    QDialog *m_verifyDialog = nullptr;
    QListWidget *m_issueList = nullptr;
    QList<PlanIssue> m_issues;
};
#endif // MAINWINDOW_H
