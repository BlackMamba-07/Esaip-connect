#pragma once

#include <QLabel>

// Pastille ronde portant l'initiale d'un pseudo (aucune image externe).
// Taille et couleurs : voir #avatar dans style.qss.
class Avatar : public QLabel
{
    Q_OBJECT

public:
    explicit Avatar(QWidget *parent = nullptr);

    void setPseudo(const QString &pseudo);
};
