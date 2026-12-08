#include "MainWindow.h"

#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include "Protocol.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_userLabel(new QLabel)
{
    setWindowTitle(Protocol::applicationName());
    setMinimumSize(800, 550);

    m_userLabel->setObjectName("userLabel");
    m_userLabel->setTextFormat(Qt::PlainText);
    m_userLabel->setAlignment(Qt::AlignCenter);

    auto *logoutButton = new QPushButton(QStringLiteral("Se déconnecter"));
    logoutButton->setObjectName("logoutButton");
    connect(logoutButton, &QPushButton::clicked, this, &MainWindow::logoutRequested);

    auto *central = new QWidget;
    auto *layout = new QVBoxLayout(central);
    layout->addStretch();
    layout->addWidget(m_userLabel);
    layout->addWidget(logoutButton, 0, Qt::AlignHCenter);
    layout->addStretch();
    setCentralWidget(central);
}

void MainWindow::setCurrentUser(const QString &pseudo)
{
    m_userLabel->setText(QStringLiteral("Connecté en tant que %1").arg(pseudo));
    setWindowTitle(QStringLiteral("%1 - %2").arg(Protocol::applicationName(), pseudo));
}
