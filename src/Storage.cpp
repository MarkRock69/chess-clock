#include "Storage.h"

#include <QCollator>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>
#include <cmath>

using cc::IncrementType;
using cc::Stage;
using cc::StageTimeMode;
using cc::TimeControl;

// ---------------------------------------------------------------- time control JSON

static QString incrementName(IncrementType t) {
    switch (t) {
    case IncrementType::Bronstein: return QStringLiteral("bronstein");
    case IncrementType::Delay: return QStringLiteral("delay");
    default: return QStringLiteral("fischer");
    }
}

static bool parseIncrement(const QString& text, IncrementType& out) {
    const QString l = text.trimmed().toLower();
    if (l == QLatin1String("fischer")) out = IncrementType::Fischer;
    else if (l == QLatin1String("bronstein")) out = IncrementType::Bronstein;
    else if (l == QLatin1String("delay")) out = IncrementType::Delay;
    else return false;
    return true;
}

static QJsonObject stageToJson(const Stage& s, bool withMoves) {
    QJsonObject o;
    if (withMoves) o.insert("moves", s.moves);
    o.insert("time_seconds", s.timeMs / 1000.0);
    o.insert("increment_type", incrementName(s.increment));
    o.insert("increment_seconds", s.incrementMs / 1000.0);
    return o;
}

static bool stageFromJson(const QJsonObject& o, bool withMoves, Stage& s, QString& err) {
    s = Stage{};
    if (withMoves) s.moves = o.value("moves").toInt(0);
    if (!o.contains("time_seconds") || !o.value("time_seconds").isDouble()) {
        err = QStringLiteral("missing numeric \"time_seconds\"");
        return false;
    }
    s.timeMs = std::llround(o.value("time_seconds").toDouble() * 1000.0);
    s.incrementMs = std::llround(o.value("increment_seconds").toDouble(0.0) * 1000.0);
    if (o.contains("increment_type")) {
        if (!parseIncrement(o.value("increment_type").toString(), s.increment)) {
            err = QStringLiteral("\"increment_type\" must be fischer, bronstein or delay");
            return false;
        }
    }
    return true;
}

QJsonObject timeControlToJson(const TimeControl& tc) {
    QJsonObject o;
    o.insert("name", QString::fromStdString(tc.name));
    o.insert("description", QString::fromStdString(tc.description));
    o.insert("stages_enabled", tc.stagesEnabled);
    o.insert("stage_time_mode", tc.stageTimeMode == StageTimeMode::Add ? "add" : "replace");
    QJsonArray arr;
    for (const Stage& s : tc.stages) arr.append(stageToJson(s, true));
    o.insert("stages", arr);
    o.insert("white", stageToJson(tc.player[0], false));
    o.insert("black", stageToJson(tc.player[1], false));
    return o;
}

bool timeControlFromJson(const QJsonObject& o, TimeControl& out, QString* error) {
    auto fail = [&](const QString& msg) {
        if (error) *error = msg;
        return false;
    };
    TimeControl tc;
    tc.name = o.value("name").toString().toStdString();
    tc.description = o.value("description").toString().toStdString();
    tc.stagesEnabled = o.value("stages_enabled").toBool(false);
    const QString mode = o.value("stage_time_mode").toString("add").toLower();
    if (mode == QLatin1String("add")) tc.stageTimeMode = StageTimeMode::Add;
    else if (mode == QLatin1String("replace")) tc.stageTimeMode = StageTimeMode::Replace;
    else return fail(QStringLiteral("\"stage_time_mode\" must be add or replace"));

    const QJsonArray arr = o.value("stages").toArray();
    for (int i = 0; i < arr.size(); ++i) {
        Stage s;
        QString err;
        if (!stageFromJson(arr.at(i).toObject(), true, s, err))
            return fail(QStringLiteral("stage %1: %2").arg(i + 1).arg(err));
        tc.stages.push_back(s);
    }

    // "both" is a hand-writing shorthand that fills in whichever of white/black is missing.
    const char* keys[2] = {"white", "black"};
    for (int side = 0; side < 2; ++side) {
        QJsonValue v = o.value(QLatin1String(keys[side]));
        if (!v.isObject()) v = o.value("both");
        if (v.isObject()) {
            QString err;
            if (!stageFromJson(v.toObject(), false, tc.player[side], err))
                return fail(QStringLiteral("%1: %2").arg(QLatin1String(keys[side]), err));
        } else if (!tc.stagesEnabled) {
            return fail(QStringLiteral("needs \"white\" and \"black\" (or \"both\") unless stages_enabled is true"));
        }
    }

    const std::string problem = tc.validate();
    if (!problem.empty()) return fail(QString::fromStdString(problem));
    out = tc;
    return true;
}

bool sameTimeControl(const TimeControl& a, const TimeControl& b) {
    TimeControl x = a, y = b;
    x.name.clear();
    y.name.clear();
    x.description.clear();
    y.description.clear();
    // Fields that do not apply to the active mode must not make two controls "different".
    if (x.stagesEnabled) x.player = TimeControl{}.player;
    else { x.stages.clear(); x.stageTimeMode = StageTimeMode::Add; }
    if (y.stagesEnabled) y.player = TimeControl{}.player;
    else { y.stages.clear(); y.stageTimeMode = StageTimeMode::Add; }
    return timeControlToJson(x) == timeControlToJson(y);
}

// ---------------------------------------------------------------- app settings

AppSettings AppSettings::defaults() {
    AppSettings s;
    s.timeControl.name = "Rapid 10+5";
    return s;
}

QJsonObject AppSettings::toJson() const {
    QJsonObject o;
    o.insert("time_control", timeControlToJson(timeControl));
    o.insert("layout", layout == LayoutMode::Vertical ? "vertical"
                       : layout == LayoutMode::Horizontal ? "horizontal"
                       : layout == LayoutMode::Diagonal ? "diagonal" : "diagonal_alt");
    o.insert("white_first_position", whiteFirst);
    o.insert("tenths", tenths == TenthsMode::Always ? "always" : tenths == TenthsMode::Below ? "below" : "never");
    o.insert("tenths_below_seconds", tenthsBelowMs / 1000.0);
    o.insert("penalty_seconds", penaltyMs / 1000.0);
    o.insert("sound", sound);
    o.insert("confirm_reset", confirmReset);
    o.insert("unify_time_settings", unifyTime);
    return o;
}

AppSettings AppSettings::fromJson(const QJsonObject& o) {
    AppSettings s = defaults();
    TimeControl tc;
    if (timeControlFromJson(o.value("time_control").toObject(), tc, nullptr)) s.timeControl = tc;

    const QString layout = o.value("layout").toString();
    if (layout == QLatin1String("horizontal")) s.layout = LayoutMode::Horizontal;
    else if (layout == QLatin1String("diagonal")) s.layout = LayoutMode::Diagonal;
    else if (layout == QLatin1String("diagonal_alt")) s.layout = LayoutMode::DiagonalAlt;
    else s.layout = LayoutMode::Vertical;

    s.whiteFirst = o.value("white_first_position").toBool(true);

    const QString tenths = o.value("tenths").toString();
    if (tenths == QLatin1String("always")) s.tenths = TenthsMode::Always;
    else if (tenths == QLatin1String("never")) s.tenths = TenthsMode::Never;
    else s.tenths = TenthsMode::Below;

    s.tenthsBelowMs = std::clamp<qint64>(
        std::llround(o.value("tenths_below_seconds").toDouble(15.0) * 1000.0), 0, 3599900);
    s.penaltyMs = std::max<qint64>(0, std::llround(o.value("penalty_seconds").toDouble(30.0) * 1000.0));
    s.sound = o.value("sound").toBool(true);
    s.confirmReset = o.value("confirm_reset").toBool(true);
    s.unifyTime = o.value("unify_time_settings").toBool(false);
    return s;
}

static QString dataDir() {
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

static QString settingsPath() {
    return dataDir() + QStringLiteral("/settings.json");
}

AppSettings loadSettings() {
    QFile f(settingsPath());
    if (!f.open(QIODevice::ReadOnly)) return AppSettings::defaults();
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return AppSettings::defaults();
    return AppSettings::fromJson(doc.object());
}

bool saveSettings(const AppSettings& s) {
    QDir().mkpath(dataDir());
    QSaveFile f(settingsPath());
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(s.toJson()).toJson(QJsonDocument::Indented));
    return f.commit();
}

// ---------------------------------------------------------------- presets folder

namespace PresetStore {

QString dirPath() {
    return dataDir() + QStringLiteral("/presets");
}

int restoreBuiltins() {
    QDir().mkpath(dirPath());
    int copied = 0;
    const QDir res(QStringLiteral(":/presets"));
    for (const QString& name : res.entryList(QStringList{QStringLiteral("*.json")}, QDir::Files)) {
        const QString dest = dirPath() + QLatin1Char('/') + name;
        if (QFileInfo::exists(dest)) continue;
        if (QFile::copy(res.filePath(name), dest)) {
            // Files copied out of the resource system are read-only; make them editable.
            QFile::setPermissions(dest, QFileDevice::ReadOwner | QFileDevice::WriteOwner |
                                            QFileDevice::ReadGroup | QFileDevice::ReadOther);
            ++copied;
        }
    }
    return copied;
}

void ensureSeeded() {
    if (!QDir(dirPath()).exists()) {
        QDir().mkpath(dirPath());
        restoreBuiltins();
    }
}

QList<PresetEntry> list(QStringList* problems) {
    QList<PresetEntry> out;
    const QDir dir(dirPath());
    const QFileInfoList files = dir.entryInfoList(QStringList{QStringLiteral("*.json")}, QDir::Files, QDir::Name);
    for (const QFileInfo& fi : files) {
        QFile f(fi.absoluteFilePath());
        if (!f.open(QIODevice::ReadOnly)) {
            if (problems) problems->append(fi.fileName() + QStringLiteral(": cannot be opened"));
            continue;
        }
        QJsonParseError pe;
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
        if (doc.isNull() || !doc.isObject()) {
            if (problems) problems->append(fi.fileName() + QStringLiteral(": invalid JSON (") + pe.errorString() + QLatin1Char(')'));
            continue;
        }
        PresetEntry e;
        QString err;
        if (!timeControlFromJson(doc.object(), e.tc, &err)) {
            if (problems) problems->append(fi.fileName() + QStringLiteral(": ") + err);
            continue;
        }
        if (e.tc.name.empty()) e.tc.name = fi.completeBaseName().toStdString();
        e.path = fi.absoluteFilePath();
        out.append(e);
    }
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(out.begin(), out.end(), [&](const PresetEntry& a, const PresetEntry& b) {
        return collator.compare(QString::fromStdString(a.tc.name), QString::fromStdString(b.tc.name)) < 0;
    });
    return out;
}

QString pathForName(const QString& name) {
    QString base = name.toLower();
    base.replace(QRegularExpression(QStringLiteral("[^a-z0-9]+")), QStringLiteral("-"));
    base.remove(QRegularExpression(QStringLiteral("^-+|-+$")));
    if (base.isEmpty()) base = QStringLiteral("preset");
    return dirPath() + QLatin1Char('/') + base + QStringLiteral(".json");
}

bool save(const TimeControl& tc, QString* error) {
    QDir().mkpath(dirPath());
    QSaveFile f(pathForName(QString::fromStdString(tc.name)));
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) *error = f.errorString();
        return false;
    }
    f.write(QJsonDocument(timeControlToJson(tc)).toJson(QJsonDocument::Indented));
    if (!f.commit()) {
        if (error) *error = f.errorString();
        return false;
    }
    return true;
}

}  // namespace PresetStore
