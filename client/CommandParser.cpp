#include "CommandParser.h"

namespace {

// Sépare "mot reste du texte" au premier blanc.
void splitFirstWord(const QString &input, QString &first, QString &rest)
{
    qsizetype i = 0;
    while (i < input.size() && !input.at(i).isSpace())
        ++i;
    first = input.left(i);
    rest = input.mid(i).trimmed();
}

} // namespace

Command CommandParser::parse(const QString &input)
{
    Command command;
    const QString trimmed = input.trimmed();
    if (trimmed.isEmpty())
        return command;

    if (!trimmed.startsWith('/')) {
        command.type = Command::Type::Text;
        command.text = trimmed;
        return command;
    }

    QString name;
    QString rest;
    splitFirstWord(trimmed, name, rest);
    name = name.toLower(); // /MSG et /msg sont équivalents

    if (name == "/msg") {
        QString target;
        QString text;
        splitFirstWord(rest, target, text);
        if (target.isEmpty() || text.isEmpty()) {
            command.type = Command::Type::Invalid;
            command.text = QStringLiteral("Usage : /msg pseudo texte");
            return command;
        }
        command.type = Command::Type::PrivateMessage;
        command.target = target;
        command.text = text;
    } else if (name == "/join") {
        QString room;
        QString extra;
        splitFirstWord(rest, room, extra);
        if (room.isEmpty() || !extra.isEmpty()) {
            command.type = Command::Type::Invalid;
            command.text = QStringLiteral("Usage : /join salon");
            return command;
        }
        command.type = Command::Type::Join;
        command.target = room;
    } else if (name == "/leave") {
        QString room;
        QString extra;
        splitFirstWord(rest, room, extra);
        if (room.isEmpty() || !extra.isEmpty()) {
            command.type = Command::Type::Invalid;
            command.text = QStringLiteral("Usage : /leave salon");
            return command;
        }
        command.type = Command::Type::Leave;
        command.target = room;
    } else if (name == "/quit") {
        command.type = Command::Type::Quit;
    } else if (name == "/help" || name == "/aide") {
        command.type = Command::Type::Help;
    } else {
        command.type = Command::Type::Help;
        command.target = name; // commande inconnue : on affiche l'aide
    }
    return command;
}

QString CommandParser::helpText()
{
    return QStringLiteral("Commandes disponibles :\n"
                          "/msg pseudo texte : envoyer un message privé\n"
                          "/join salon : rejoindre un salon\n"
                          "/leave salon : quitter un salon\n"
                          "/quit : se déconnecter\n"
                          "/help : afficher cette aide");
}
