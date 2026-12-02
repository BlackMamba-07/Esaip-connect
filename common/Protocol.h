#pragma once

#include <QString>
#include <QtGlobal>

// Constantes et outils du protocole partagés par le client et le serveur.
// Le format des messages (JSON, un objet par ligne) sera ajouté en phase 1.
namespace Protocol {

constexpr quint16 DefaultPort = 5050;

// Au-delà de cette taille, une ligne est considérée comme malveillante
// et le serveur ferme la connexion.
constexpr int MaxLineSize = 16 * 1024;

QString applicationName();

} // namespace Protocol
