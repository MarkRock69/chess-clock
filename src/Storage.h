// Settings, time-control JSON and the presets folder.
#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

#include "ClockEngine.h"

// Diagonal: dividing line runs top-right to bottom-left. DiagonalAlt: top-left to bottom-right.
enum class LayoutMode { Vertical, Horizontal, Diagonal, DiagonalAlt };
enum class TenthsMode { Always, Below, Never };

struct AppSettings {
    cc::TimeControl timeControl;
    LayoutMode layout = LayoutMode::Vertical;
    bool whiteFirst = true;          // White occupies the left / top / upper-left position
    TenthsMode tenths = TenthsMode::Below;
    qint64 tenthsBelowMs = 15000;
    qint64 penaltyMs = 30000;
    bool sound = true;
    bool confirmReset = true;        // ask before resetting a game in progress
    bool unifyTime = false;          // settings dialog: one time section for both players

    static AppSettings defaults();
    QJsonObject toJson() const;
    static AppSettings fromJson(const QJsonObject& o);
};

QJsonObject timeControlToJson(const cc::TimeControl& tc);
bool timeControlFromJson(const QJsonObject& o, cc::TimeControl& out, QString* error);
// Equality that ignores the preset name and description.
bool sameTimeControl(const cc::TimeControl& a, const cc::TimeControl& b);

struct PresetEntry {
    QString path;
    cc::TimeControl tc;
};

namespace PresetStore {
QString dirPath();                      // ~/.local/share/chessclock/presets
void ensureSeeded();                    // first run: create the folder and copy the built-ins
int restoreBuiltins();                  // copy any missing built-in files; returns how many
QList<PresetEntry> list(QStringList* problems = nullptr);
QString pathForName(const QString& name);
bool save(const cc::TimeControl& tc, QString* error);
}  // namespace PresetStore

AppSettings loadSettings();
bool saveSettings(const AppSettings& s);
