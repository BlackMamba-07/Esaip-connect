#pragma once

#include <QByteArray>
#include <QList>

#include "Protocol.h"

// Reconstitue des lignes complètes à partir des morceaux reçus du réseau.
//
// TCP transmet un flux d'octets, pas des messages : une lecture peut contenir
// une demi-ligne, ou trois lignes collées. On accumule donc les octets et on
// ne rend que les lignes terminées par '\n'.
//
// Utilisation :
//     buffer.append(socket->readAll());
//     for (const QByteArray &line : buffer.takeLines()) { ... }
//     if (buffer.hasOverflow()) socket->disconnectFromHost();
class LineBuffer
{
public:
    explicit LineBuffer(int maxLineSize = Protocol::MaxLineSize);

    void append(const QByteArray &data);

    // Extrait les lignes complètes, sans '\n' ni '\r' final, lignes vides ignorées.
    // Les octets d'une ligne inachevée restent en attente du prochain append().
    QList<QByteArray> takeLines();

    // Vrai dès qu'une ligne dépasse la taille maximale. Le tampon est alors
    // vidé et ne rend plus rien : la connexion doit être fermée.
    bool hasOverflow() const;

    void clear();

private:
    QByteArray m_buffer;
    int m_maxLineSize;
    bool m_overflow = false;
};
