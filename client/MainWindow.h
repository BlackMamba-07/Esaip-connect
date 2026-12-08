#pragma once

#include <QMainWindow>

class QLabel;

// Fenêtre principale. Phase 3 : version provisoire qui confirme la connexion
// et permet de se déconnecter. Contacts, discussions et salons : phases 4 à 6.
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

    void setCurrentUser(const QString &pseudo);

signals:
    void logoutRequested();

private:
    QLabel *m_userLabel;
};
