/*
 * Copyright (C) 2023-2024 LingmoOS Team.
 *
 * Author:     Kate Leet (kate@lingmoos.com)
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFile>
#include <QDir>
#include <QSaveFile>
#include <QSettings>
#include <QDebug>

#include <pwd.h>
#include <unistd.h>

static const QString s_autologinFile = QStringLiteral("/etc/sddm.conf.d/lingmo-autologin.conf");

// SDDM reads /usr/lib/sddm/sddm.conf.d, then /etc/sddm.conf.d, then /etc/sddm.conf
// (the last one wins): drops every [Autologin] User= line under /etc, so the only
// one left is the one this helper writes. Line-based, to keep the rest of each
// file (comments, list values) exactly as it was.
static bool removeAutologinUser(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return true;
    const QList<QByteArray> lines = file.readAll().split('\n');
    file.close();

    QByteArray out;
    bool inAutologin = false, changed = false;
    for (int i = 0; i < lines.size(); ++i) {
        const QByteArray trimmed = lines.at(i).trimmed();
        if (trimmed.startsWith('['))
            inAutologin = (trimmed == "[Autologin]");
        else if (inAutologin && trimmed.startsWith("User") && trimmed.mid(4).trimmed().startsWith('=')) {
            changed = true;
            continue;
        }
        out += lines.at(i);
        if (i < lines.size() - 1)
            out += '\n';
    }
    if (!changed)
        return true;

    QSaveFile save(path);
    if (!save.open(QIODevice::WriteOnly) || save.write(out) != out.size() || !save.commit()) {
        qWarning() << "cannot rewrite" << path;
        return false;
    }
    return true;
}

static int setAutologin(bool enable, const QString &requestedUser)
{
    // Through pkexec, only the caller's own account may be logged in without a
    // password; turning autologin off is always allowed.
    QString user = requestedUser;
    const QByteArray pkexecUid = qgetenv("PKEXEC_UID");
    if (enable) {
        if (!pkexecUid.isEmpty()) {
            bool ok = false;
            const uid_t uid = pkexecUid.toUInt(&ok);
            struct passwd *pw = ok ? getpwuid(uid) : nullptr;
            if (!pw || QString::fromLocal8Bit(pw->pw_name) != user) {
                qWarning() << "autologin can only be enabled for the calling user";
                return 1;
            }
        } else if (user.isEmpty() || !getpwnam(user.toLocal8Bit().constData())) {
            qWarning() << "unknown user" << user;
            return 1;
        }
    }

    bool ok = removeAutologinUser(QStringLiteral("/etc/sddm.conf"));
    const QDir confDir(QStringLiteral("/etc/sddm.conf.d"));
    for (const QFileInfo &fi : confDir.entryInfoList({QStringLiteral("*.conf")}, QDir::Files))
        ok = removeAutologinUser(fi.absoluteFilePath()) && ok;
    QFile::remove(s_autologinFile);

    if (enable) {
        confDir.mkpath(QStringLiteral("."));
        QSaveFile save(s_autologinFile);
        // Session= left out: SDDM then starts the last session the user picked
        const QByteArray data = "# Written by lingmo-sddm-helper (Settings > Users > Automatic login)\n"
                                "[Autologin]\nUser=" + user.toLocal8Bit() + "\nRelogin=false\n";
        if (!save.open(QIODevice::WriteOnly) || save.write(data) != data.size() || !save.commit()) {
            qWarning() << "cannot write" << s_autologinFile;
            return 1;
        }
        QFile::setPermissions(s_autologinFile, QFile::ReadOwner | QFile::WriteOwner
                                               | QFile::ReadGroup | QFile::ReadOther);
    }
    return ok ? 0 : 1;
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption dpiOption(QStringLiteral("dpi"), QStringLiteral("Set DPI"));
    parser.addOption(dpiOption);
    // Keep --autologin as argv[1]: its polkit action (auth_admin_keep) is chosen by it
    QCommandLineOption autologinOption(QStringLiteral("autologin"),
                                       QStringLiteral("SDDM automatic login: enable <user> | disable"));
    parser.addOption(autologinOption);
    parser.addPositionalArgument("value", "Value");

    parser.process(app);

    if (parser.isSet(autologinOption)) {
        // Otherwise "--dpi 96 --autologin ..." would ride on the DPI action (no auth)
        if (app.arguments().value(1) != QLatin1String("--autologin")) {
            qWarning() << "--autologin must be the first argument";
            return 2;
        }
        const QStringList args = parser.positionalArguments();
        const QString mode = args.value(0);
        if (mode == QLatin1String("enable") && args.size() == 2)
            return setAutologin(true, args.at(1));
        if (mode == QLatin1String("disable") && args.size() == 1)
            return setAutologin(false, QString());
        qWarning() << "usage: lingmo-sddm-helper --autologin enable <user> | disable";
        return 2;
    }

    if (parser.isSet(dpiOption)) {
        int value = parser.positionalArguments().value(0).toInt();
        int minValue = 96;

        if (value < minValue)
            value = minValue;

        QDir dir("/etc/sddm.conf.d");

        if (!dir.exists()) {
            dir.mkpath("/etc/sddm.conf.d");
        }

        QSettings settings("/etc/sddm.conf.d/dpi.conf", QSettings::IniFormat);
        settings.beginGroup("X11");
        settings.setValue("ServerArguments", QString("-nolisten tcp -dpi %1").arg(value));
    }

    return 0;
}
