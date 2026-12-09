#pragma once

#include <QString>

// Résultat de l'analyse d'une saisie.
struct Command
{
    enum class Type {
        Empty,          // rien à faire
        Text,           // message pour la conversation ouverte
        PrivateMessage, // /msg pseudo texte
        Join,           // /join salon
        Leave,          // /leave salon
        Quit,           // /quit
        Help,           // /help, ou commande inconnue (target = la commande)
        Invalid         // commande connue mal utilisée (text = rappel d'usage)
    };

    Type type = Type::Empty;
    QString target; // pseudo, salon ou commande inconnue
    QString text;   // texte du message, ou rappel d'usage
};

// Transforme le texte tapé dans le champ de saisie en action.
// Aucune dépendance à l'interface ni au réseau : facile à tester.
class CommandParser
{
public:
    static Command parse(const QString &input);
    static QString helpText();
};
