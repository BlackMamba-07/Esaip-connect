#pragma once

#include <QWidget>

class NetworkClient;
class Spinner;
class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;

// Écran de connexion et d'inscription. Interface uniquement : les échanges
// passent par NetworkClient, les règles par Validation.
class LoginWindow : public QWidget
{
    Q_OBJECT

public:
    explicit LoginWindow(NetworkClient *client, QWidget *parent = nullptr);

    void showError(const QString &text);
    void showInfo(const QString &text);

    // Réactive le formulaire et efface le mot de passe (après une déconnexion).
    void reset();

signals:
    void loggedIn(const QString &pseudo);

private slots:
    void onLoginClicked();
    void onRegisterClicked();
    void onConnected();
    void onConnectionFailed(const QString &reason);
    void onDisconnected();
    void onRequestSucceeded(const QString &request);
    void onRequestFailed(const QString &request, const QString &code, const QString &message);

private:
    enum class Action { None, Register, Login };

    void start(Action action);
    void sendPendingAction();
    void finish();
    void setBusy(bool busy);
    // Erreur : message, puis la carte tremble.
    void fail(const QString &text);
    void setMessage(const QString &text, const char *kind);

    NetworkClient *m_client;
    QLineEdit *m_hostEdit;
    QSpinBox *m_portSpin;
    QLineEdit *m_pseudoEdit;
    QLineEdit *m_passwordEdit;
    QPushButton *m_loginButton;
    QPushButton *m_registerButton;
    QLabel *m_messageLabel;
    QFrame *m_card = nullptr;
    Spinner *m_loginSpinner = nullptr;
    Spinner *m_registerSpinner = nullptr;
    Action m_pending = Action::None;
};
