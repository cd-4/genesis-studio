/****************************************************************************
** Meta object code from reading C++ file 'director.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.12.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../app/director.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>


#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'director.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 69
#error "This file was generated using the moc from 6.12.1. It"
#error "cannot be used with the include files from this version of Qt."
#error "(The moc has changed too much.)"
#endif

#ifndef Q_CONSTINIT
#define Q_CONSTINIT
#endif

QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
QT_WARNING_DISABLE_GCC("-Wuseless-cast")
namespace {
struct qt_meta_tag_ZN8director8DirectorE_t {};
} // unnamed namespace

template <> constexpr inline auto director::Director::qt_create_metaobjectdata<qt_meta_tag_ZN8director8DirectorE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData {
        "director::Director",
        "projectChanged",
        "",
        "recentProjectsChanged",
        "lastErrorChanged",
        "jobsChanged",
        "providersChanged",
        "chatChanged",
        "currentSceneChanged",
        "dictationChanged",
        "thumbnailsChanged",
        "exportChanged",
        "busyEditsChanged",
        "toast",
        "message",
        "kind",
        "transcriptionReady",
        "field",
        "text",
        "jobCompleted",
        "jobId",
        "ok",
        "newProject",
        "folder",
        "name",
        "openProject",
        "closeProject",
        "forgetRecent",
        "path",
        "url",
        "relOrAbs",
        "localPath",
        "thumbnail",
        "videoRel",
        "revision",
        "probe",
        "QVariantMap",
        "rel",
        "revealInFileManager",
        "setProjectSetting",
        "key",
        "QVariant",
        "value",
        "setVibeText",
        "addVibeRef",
        "fileUrl",
        "removeVibeRef",
        "addCharacter",
        "updateCharacter",
        "slug",
        "fields",
        "removeCharacter",
        "composeCharacterSheet",
        "modelKey",
        "generateCharacterSheet",
        "promptOverride",
        "setCharacterSheet",
        "importCharacterSheet",
        "addCharacterInspiration",
        "removeCharacterImage",
        "addOutfit",
        "character",
        "prompt",
        "updateOutfit",
        "removeOutfit",
        "composeOutfitSheet",
        "outfit",
        "generateOutfitSheet",
        "setOutfitSheet",
        "importOutfitSheet",
        "removeOutfitImage",
        "addLocation",
        "updateLocation",
        "removeLocation",
        "composeLocationImage",
        "generateLocationImage",
        "importLocationRef",
        "removeLocationRef",
        "addPerformance",
        "newRecordingPath",
        "updatePerformance",
        "removePerformance",
        "extractPerformanceFrames",
        "count",
        "addScene",
        "title",
        "updateScene",
        "removeScene",
        "moveScene",
        "index",
        "mentionSuggestions",
        "QVariantList",
        "prefix",
        "resolveCast",
        "scene",
        "composeScene",
        "generateTake",
        "selectTake",
        "take",
        "removeTake",
        "importTake",
        "updateTake",
        "generateVoiceLine",
        "dialogueIndex",
        "createEdit",
        "updateEdit",
        "edit",
        "removeEdit",
        "grayboxBoxesAt",
        "tracks",
        "t",
        "grayboxSetKey",
        "trackId",
        "x",
        "y",
        "w",
        "h",
        "grayboxRemoveKey",
        "grayboxAddTrack",
        "mode",
        "renderEdit",
        "submit",
        "composeEdit",
        "timeline",
        "exportTimeline",
        "cancelExport",
        "cancelJob",
        "id",
        "retryJob",
        "removeJob",
        "clearFinishedJobs",
        "setApiKey",
        "providerId",
        "hasApiKey",
        "refreshModels",
        "modelsFor",
        "capability",
        "modelInfo",
        "defaultModel",
        "setDefaultModel",
        "projectOnly",
        "voicesFor",
        "addCustomProvider",
        "baseUrl",
        "needsKey",
        "removeCustomProvider",
        "addCustomModel",
        "modelId",
        "caps",
        "maxRefImages",
        "acceptsRefVideo",
        "removeCustomModel",
        "templateNames",
        "templateText",
        "templateSource",
        "saveTemplate",
        "perProject",
        "resetTemplate",
        "chatSend",
        "chatConfirm",
        "callId",
        "approve",
        "chatStop",
        "chatClear",
        "startDictation",
        "stopDictation",
        "projectOpen",
        "projectName",
        "projectPath",
        "meta",
        "vibe",
        "characters",
        "locations",
        "performances",
        "scenes",
        "recentProjects",
        "lastError",
        "jobs",
        "activeJobs",
        "providers",
        "models",
        "providersRevision",
        "chatMessages",
        "chatStreaming",
        "chatBusy",
        "chatPending",
        "chatError",
        "currentScene",
        "dictating",
        "dictationField",
        "thumbRevision",
        "exporting",
        "exportProgress",
        "busyEdits",
        "ffmpegAvailable",
        "version",
        "keyStorage",
        "vibePresets",
        "outfitPresets",
        "capabilities"
    };

    QtMocHelpers::UintData qt_methods {
        // Signal 'projectChanged'
        QtMocHelpers::SignalData<void()>(1, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'recentProjectsChanged'
        QtMocHelpers::SignalData<void()>(3, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'lastErrorChanged'
        QtMocHelpers::SignalData<void()>(4, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'jobsChanged'
        QtMocHelpers::SignalData<void()>(5, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'providersChanged'
        QtMocHelpers::SignalData<void()>(6, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'chatChanged'
        QtMocHelpers::SignalData<void()>(7, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'currentSceneChanged'
        QtMocHelpers::SignalData<void()>(8, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'dictationChanged'
        QtMocHelpers::SignalData<void()>(9, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'thumbnailsChanged'
        QtMocHelpers::SignalData<void()>(10, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'exportChanged'
        QtMocHelpers::SignalData<void()>(11, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'busyEditsChanged'
        QtMocHelpers::SignalData<void()>(12, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'toast'
        QtMocHelpers::SignalData<void(const QString &, const QString &)>(13, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 14 }, { QMetaType::QString, 15 },
        }}),
        // Signal 'transcriptionReady'
        QtMocHelpers::SignalData<void(const QString &, const QString &)>(16, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 17 }, { QMetaType::QString, 18 },
        }}),
        // Signal 'jobCompleted'
        QtMocHelpers::SignalData<void(const QString &, bool)>(19, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 20 }, { QMetaType::Bool, 21 },
        }}),
        // Method 'newProject'
        QtMocHelpers::MethodData<bool(const QString &, const QString &)>(22, 2, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 23 }, { QMetaType::QString, 24 },
        }}),
        // Method 'openProject'
        QtMocHelpers::MethodData<bool(const QString &)>(25, 2, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 23 },
        }}),
        // Method 'closeProject'
        QtMocHelpers::MethodData<void()>(26, 2, QMC::AccessPublic, QMetaType::Void),
        // Method 'forgetRecent'
        QtMocHelpers::MethodData<void(const QString &)>(27, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 28 },
        }}),
        // Method 'url'
        QtMocHelpers::MethodData<QString(const QString &) const>(29, 2, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 30 },
        }}),
        // Method 'localPath'
        QtMocHelpers::MethodData<QString(const QString &) const>(31, 2, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 29 },
        }}),
        // Method 'thumbnail'
        QtMocHelpers::MethodData<QString(const QString &, int)>(32, 2, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 33 }, { QMetaType::Int, 34 },
        }}),
        // Method 'thumbnail'
        QtMocHelpers::MethodData<QString(const QString &)>(32, 2, QMC::AccessPublic | QMC::MethodCloned, QMetaType::QString, {{
            { QMetaType::QString, 33 },
        }}),
        // Method 'probe'
        QtMocHelpers::MethodData<QVariantMap(const QString &) const>(35, 2, QMC::AccessPublic, 0x80000000 | 36, {{
            { QMetaType::QString, 37 },
        }}),
        // Method 'revealInFileManager'
        QtMocHelpers::MethodData<void(const QString &) const>(38, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 37 },
        }}),
        // Method 'setProjectSetting'
        QtMocHelpers::MethodData<void(const QString &, const QVariant &)>(39, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 40 }, { 0x80000000 | 41, 42 },
        }}),
        // Method 'setVibeText'
        QtMocHelpers::MethodData<void(const QString &)>(43, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 18 },
        }}),
        // Method 'addVibeRef'
        QtMocHelpers::MethodData<void(const QString &)>(44, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 45 },
        }}),
        // Method 'removeVibeRef'
        QtMocHelpers::MethodData<void(const QString &)>(46, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 37 },
        }}),
        // Method 'addCharacter'
        QtMocHelpers::MethodData<QString(const QString &)>(47, 2, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 24 },
        }}),
        // Method 'updateCharacter'
        QtMocHelpers::MethodData<void(const QString &, const QVariantMap &)>(48, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 49 }, { 0x80000000 | 36, 50 },
        }}),
        // Method 'removeCharacter'
        QtMocHelpers::MethodData<void(const QString &)>(51, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 49 },
        }}),
        // Method 'composeCharacterSheet'
        QtMocHelpers::MethodData<QVariantMap(const QString &, const QString &)>(52, 2, QMC::AccessPublic, 0x80000000 | 36, {{
            { QMetaType::QString, 49 }, { QMetaType::QString, 53 },
        }}),
        // Method 'composeCharacterSheet'
        QtMocHelpers::MethodData<QVariantMap(const QString &)>(52, 2, QMC::AccessPublic | QMC::MethodCloned, 0x80000000 | 36, {{
            { QMetaType::QString, 49 },
        }}),
        // Method 'generateCharacterSheet'
        QtMocHelpers::MethodData<QString(const QString &, const QString &, const QString &)>(54, 2, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 49 }, { QMetaType::QString, 53 }, { QMetaType::QString, 55 },
        }}),
        // Method 'generateCharacterSheet'
        QtMocHelpers::MethodData<QString(const QString &, const QString &)>(54, 2, QMC::AccessPublic | QMC::MethodCloned, QMetaType::QString, {{
            { QMetaType::QString, 49 }, { QMetaType::QString, 53 },
        }}),
        // Method 'generateCharacterSheet'
        QtMocHelpers::MethodData<QString(const QString &)>(54, 2, QMC::AccessPublic | QMC::MethodCloned, QMetaType::QString, {{
            { QMetaType::QString, 49 },
        }}),
        // Method 'setCharacterSheet'
        QtMocHelpers::MethodData<void(const QString &, const QString &)>(56, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 49 }, { QMetaType::QString, 37 },
        }}),
        // Method 'importCharacterSheet'
        QtMocHelpers::MethodData<void(const QString &, const QString &)>(57, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 49 }, { QMetaType::QString, 45 },
        }}),
        // Method 'addCharacterInspiration'
        QtMocHelpers::MethodData<void(const QString &, const QString &)>(58, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 49 }, { QMetaType::QString, 45 },
        }}),
        // Method 'removeCharacterImage'
        QtMocHelpers::MethodData<void(const QString &, const QString &)>(59, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 49 }, { QMetaType::QString, 37 },
        }}),
        // Method 'addOutfit'
        QtMocHelpers::MethodData<QString(const QString &, const QString &, const QString &)>(60, 2, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 61 }, { QMetaType::QString, 24 }, { QMetaType::QString, 62 },
        }}),
        // Method 'updateOutfit'
        QtMocHelpers::MethodData<void(const QString &, const QString &, const QVariantMap &)>(63, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 61 }, { QMetaType::QString, 49 }, { 0x80000000 | 36, 50 },
        }}),
        // Method 'removeOutfit'
        QtMocHelpers::MethodData<void(const QString &, const QString &)>(64, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 61 }, { QMetaType::QString, 49 },
        }}),
        // Method 'composeOutfitSheet'
        QtMocHelpers::MethodData<QVariantMap(const QString &, const QString &, const QString &)>(65, 2, QMC::AccessPublic, 0x80000000 | 36, {{
            { QMetaType::QString, 61 }, { QMetaType::QString, 66 }, { QMetaType::QString, 53 },
        }}),
        // Method 'composeOutfitSheet'
        QtMocHelpers::MethodData<QVariantMap(const QString &, const QString &)>(65, 2, QMC::AccessPublic | QMC::MethodCloned, 0x80000000 | 36, {{
            { QMetaType::QString, 61 }, { QMetaType::QString, 66 },
        }}),
        // Method 'generateOutfitSheet'
        QtMocHelpers::MethodData<QString(const QString &, const QString &, const QString &, const QString &)>(67, 2, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 61 }, { QMetaType::QString, 66 }, { QMetaType::QString, 53 }, { QMetaType::QString, 55 },
        }}),
        // Method 'generateOutfitSheet'
        QtMocHelpers::MethodData<QString(const QString &, const QString &, const QString &)>(67, 2, QMC::AccessPublic | QMC::MethodCloned, QMetaType::QString, {{
            { QMetaType::QString, 61 }, { QMetaType::QString, 66 }, { QMetaType::QString, 53 },
        }}),
        // Method 'generateOutfitSheet'
        QtMocHelpers::MethodData<QString(const QString &, const QString &)>(67, 2, QMC::AccessPublic | QMC::MethodCloned, QMetaType::QString, {{
            { QMetaType::QString, 61 }, { QMetaType::QString, 66 },
        }}),
        // Method 'setOutfitSheet'
        QtMocHelpers::MethodData<void(const QString &, const QString &, const QString &)>(68, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 61 }, { QMetaType::QString, 66 }, { QMetaType::QString, 37 },
        }}),
        // Method 'importOutfitSheet'
        QtMocHelpers::MethodData<void(const QString &, const QString &, const QString &)>(69, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 61 }, { QMetaType::QString, 66 }, { QMetaType::QString, 45 },
        }}),
        // Method 'removeOutfitImage'
        QtMocHelpers::MethodData<void(const QString &, const QString &, const QString &)>(70, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 61 }, { QMetaType::QString, 66 }, { QMetaType::QString, 37 },
        }}),
        // Method 'addLocation'
        QtMocHelpers::MethodData<QString(const QString &)>(71, 2, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 24 },
        }}),
        // Method 'updateLocation'
        QtMocHelpers::MethodData<void(const QString &, const QVariantMap &)>(72, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 49 }, { 0x80000000 | 36, 50 },
        }}),
        // Method 'removeLocation'
        QtMocHelpers::MethodData<void(const QString &)>(73, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 49 },
        }}),
        // Method 'composeLocationImage'
        QtMocHelpers::MethodData<QVariantMap(const QString &, const QString &)>(74, 2, QMC::AccessPublic, 0x80000000 | 36, {{
            { QMetaType::QString, 49 }, { QMetaType::QString, 53 },
        }}),
        // Method 'composeLocationImage'
        QtMocHelpers::MethodData<QVariantMap(const QString &)>(74, 2, QMC::AccessPublic | QMC::MethodCloned, 0x80000000 | 36, {{
            { QMetaType::QString, 49 },
        }}),
        // Method 'generateLocationImage'
        QtMocHelpers::MethodData<QString(const QString &, const QString &, const QString &)>(75, 2, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 49 }, { QMetaType::QString, 53 }, { QMetaType::QString, 55 },
        }}),
        // Method 'generateLocationImage'
        QtMocHelpers::MethodData<QString(const QString &, const QString &)>(75, 2, QMC::AccessPublic | QMC::MethodCloned, QMetaType::QString, {{
            { QMetaType::QString, 49 }, { QMetaType::QString, 53 },
        }}),
        // Method 'generateLocationImage'
        QtMocHelpers::MethodData<QString(const QString &)>(75, 2, QMC::AccessPublic | QMC::MethodCloned, QMetaType::QString, {{
            { QMetaType::QString, 49 },
        }}),
        // Method 'importLocationRef'
        QtMocHelpers::MethodData<void(const QString &, const QString &)>(76, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 49 }, { QMetaType::QString, 45 },
        }}),
        // Method 'removeLocationRef'
        QtMocHelpers::MethodData<void(const QString &, const QString &)>(77, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 49 }, { QMetaType::QString, 37 },
        }}),
        // Method 'addPerformance'
        QtMocHelpers::MethodData<QString(const QString &, const QString &)>(78, 2, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 24 }, { QMetaType::QString, 45 },
        }}),
        // Method 'newRecordingPath'
        QtMocHelpers::MethodData<QString() const>(79, 2, QMC::AccessPublic, QMetaType::QString),
        // Method 'updatePerformance'
        QtMocHelpers::MethodData<void(const QString &, const QVariantMap &)>(80, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 49 }, { 0x80000000 | 36, 50 },
        }}),
        // Method 'removePerformance'
        QtMocHelpers::MethodData<void(const QString &)>(81, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 49 },
        }}),
        // Method 'extractPerformanceFrames'
        QtMocHelpers::MethodData<void(const QString &, int)>(82, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 49 }, { QMetaType::Int, 83 },
        }}),
        // Method 'extractPerformanceFrames'
        QtMocHelpers::MethodData<void(const QString &)>(82, 2, QMC::AccessPublic | QMC::MethodCloned, QMetaType::Void, {{
            { QMetaType::QString, 49 },
        }}),
        // Method 'addScene'
        QtMocHelpers::MethodData<QString(const QString &)>(84, 2, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 85 },
        }}),
        // Method 'updateScene'
        QtMocHelpers::MethodData<void(const QString &, const QVariantMap &)>(86, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 49 }, { 0x80000000 | 36, 50 },
        }}),
        // Method 'removeScene'
        QtMocHelpers::MethodData<void(const QString &)>(87, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 49 },
        }}),
        // Method 'moveScene'
        QtMocHelpers::MethodData<void(const QString &, int)>(88, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 49 }, { QMetaType::Int, 89 },
        }}),
        // Method 'mentionSuggestions'
        QtMocHelpers::MethodData<QVariantList(const QString &) const>(90, 2, QMC::AccessPublic, 0x80000000 | 91, {{
            { QMetaType::QString, 92 },
        }}),
        // Method 'resolveCast'
        QtMocHelpers::MethodData<QVariantList(const QString &) const>(93, 2, QMC::AccessPublic, 0x80000000 | 91, {{
            { QMetaType::QString, 94 },
        }}),
        // Method 'composeScene'
        QtMocHelpers::MethodData<QVariantMap(const QString &, const QString &)>(95, 2, QMC::AccessPublic, 0x80000000 | 36, {{
            { QMetaType::QString, 94 }, { QMetaType::QString, 53 },
        }}),
        // Method 'composeScene'
        QtMocHelpers::MethodData<QVariantMap(const QString &)>(95, 2, QMC::AccessPublic | QMC::MethodCloned, 0x80000000 | 36, {{
            { QMetaType::QString, 94 },
        }}),
        // Method 'generateTake'
        QtMocHelpers::MethodData<QString(const QString &, const QString &, const QString &)>(96, 2, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 94 }, { QMetaType::QString, 53 }, { QMetaType::QString, 55 },
        }}),
        // Method 'generateTake'
        QtMocHelpers::MethodData<QString(const QString &, const QString &)>(96, 2, QMC::AccessPublic | QMC::MethodCloned, QMetaType::QString, {{
            { QMetaType::QString, 94 }, { QMetaType::QString, 53 },
        }}),
        // Method 'generateTake'
        QtMocHelpers::MethodData<QString(const QString &)>(96, 2, QMC::AccessPublic | QMC::MethodCloned, QMetaType::QString, {{
            { QMetaType::QString, 94 },
        }}),
        // Method 'selectTake'
        QtMocHelpers::MethodData<void(const QString &, const QString &)>(97, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 94 }, { QMetaType::QString, 98 },
        }}),
        // Method 'removeTake'
        QtMocHelpers::MethodData<void(const QString &, const QString &)>(99, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 94 }, { QMetaType::QString, 98 },
        }}),
        // Method 'importTake'
        QtMocHelpers::MethodData<void(const QString &, const QString &)>(100, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 94 }, { QMetaType::QString, 45 },
        }}),
        // Method 'updateTake'
        QtMocHelpers::MethodData<void(const QString &, const QString &, const QVariantMap &)>(101, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 94 }, { QMetaType::QString, 98 }, { 0x80000000 | 36, 50 },
        }}),
        // Method 'generateVoiceLine'
        QtMocHelpers::MethodData<QString(const QString &, int, const QString &)>(102, 2, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 94 }, { QMetaType::Int, 103 }, { QMetaType::QString, 53 },
        }}),
        // Method 'generateVoiceLine'
        QtMocHelpers::MethodData<QString(const QString &, int)>(102, 2, QMC::AccessPublic | QMC::MethodCloned, QMetaType::QString, {{
            { QMetaType::QString, 94 }, { QMetaType::Int, 103 },
        }}),
        // Method 'createEdit'
        QtMocHelpers::MethodData<QString(const QString &, const QString &)>(104, 2, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 94 }, { QMetaType::QString, 98 },
        }}),
        // Method 'updateEdit'
        QtMocHelpers::MethodData<void(const QString &, const QString &, const QVariantMap &)>(105, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 94 }, { QMetaType::QString, 106 }, { 0x80000000 | 36, 50 },
        }}),
        // Method 'removeEdit'
        QtMocHelpers::MethodData<void(const QString &, const QString &)>(107, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 94 }, { QMetaType::QString, 106 },
        }}),
        // Method 'grayboxBoxesAt'
        QtMocHelpers::MethodData<QVariantList(const QVariantList &, double) const>(108, 2, QMC::AccessPublic, 0x80000000 | 91, {{
            { 0x80000000 | 91, 109 }, { QMetaType::Double, 110 },
        }}),
        // Method 'grayboxSetKey'
        QtMocHelpers::MethodData<QVariantList(const QVariantList &, const QString &, double, double, double, double, double) const>(111, 2, QMC::AccessPublic, 0x80000000 | 91, {{
            { 0x80000000 | 91, 109 }, { QMetaType::QString, 112 }, { QMetaType::Double, 110 }, { QMetaType::Double, 113 },
            { QMetaType::Double, 114 }, { QMetaType::Double, 115 }, { QMetaType::Double, 116 },
        }}),
        // Method 'grayboxRemoveKey'
        QtMocHelpers::MethodData<QVariantList(const QVariantList &, const QString &, double) const>(117, 2, QMC::AccessPublic, 0x80000000 | 91, {{
            { 0x80000000 | 91, 109 }, { QMetaType::QString, 112 }, { QMetaType::Double, 110 },
        }}),
        // Method 'grayboxAddTrack'
        QtMocHelpers::MethodData<QVariantList(const QVariantList &, const QString &, double) const>(118, 2, QMC::AccessPublic, 0x80000000 | 91, {{
            { 0x80000000 | 91, 109 }, { QMetaType::QString, 119 }, { QMetaType::Double, 110 },
        }}),
        // Method 'renderEdit'
        QtMocHelpers::MethodData<void(const QString &, const QString &, bool, const QString &, const QString &)>(120, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 94 }, { QMetaType::QString, 106 }, { QMetaType::Bool, 121 }, { QMetaType::QString, 53 },
            { QMetaType::QString, 55 },
        }}),
        // Method 'renderEdit'
        QtMocHelpers::MethodData<void(const QString &, const QString &, bool, const QString &)>(120, 2, QMC::AccessPublic | QMC::MethodCloned, QMetaType::Void, {{
            { QMetaType::QString, 94 }, { QMetaType::QString, 106 }, { QMetaType::Bool, 121 }, { QMetaType::QString, 53 },
        }}),
        // Method 'renderEdit'
        QtMocHelpers::MethodData<void(const QString &, const QString &, bool)>(120, 2, QMC::AccessPublic | QMC::MethodCloned, QMetaType::Void, {{
            { QMetaType::QString, 94 }, { QMetaType::QString, 106 }, { QMetaType::Bool, 121 },
        }}),
        // Method 'composeEdit'
        QtMocHelpers::MethodData<QVariantMap(const QString &, const QString &, const QString &)>(122, 2, QMC::AccessPublic, 0x80000000 | 36, {{
            { QMetaType::QString, 94 }, { QMetaType::QString, 106 }, { QMetaType::QString, 53 },
        }}),
        // Method 'composeEdit'
        QtMocHelpers::MethodData<QVariantMap(const QString &, const QString &)>(122, 2, QMC::AccessPublic | QMC::MethodCloned, 0x80000000 | 36, {{
            { QMetaType::QString, 94 }, { QMetaType::QString, 106 },
        }}),
        // Method 'timeline'
        QtMocHelpers::MethodData<QVariantList() const>(123, 2, QMC::AccessPublic, 0x80000000 | 91),
        // Method 'exportTimeline'
        QtMocHelpers::MethodData<void(const QString &)>(124, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 45 },
        }}),
        // Method 'cancelExport'
        QtMocHelpers::MethodData<void()>(125, 2, QMC::AccessPublic, QMetaType::Void),
        // Method 'cancelJob'
        QtMocHelpers::MethodData<void(const QString &)>(126, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 127 },
        }}),
        // Method 'retryJob'
        QtMocHelpers::MethodData<void(const QString &)>(128, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 127 },
        }}),
        // Method 'removeJob'
        QtMocHelpers::MethodData<void(const QString &)>(129, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 127 },
        }}),
        // Method 'clearFinishedJobs'
        QtMocHelpers::MethodData<void()>(130, 2, QMC::AccessPublic, QMetaType::Void),
        // Method 'setApiKey'
        QtMocHelpers::MethodData<void(const QString &, const QString &)>(131, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 132 }, { QMetaType::QString, 40 },
        }}),
        // Method 'hasApiKey'
        QtMocHelpers::MethodData<bool(const QString &) const>(133, 2, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 132 },
        }}),
        // Method 'refreshModels'
        QtMocHelpers::MethodData<void()>(134, 2, QMC::AccessPublic, QMetaType::Void),
        // Method 'modelsFor'
        QtMocHelpers::MethodData<QVariantList(const QString &) const>(135, 2, QMC::AccessPublic, 0x80000000 | 91, {{
            { QMetaType::QString, 136 },
        }}),
        // Method 'modelInfo'
        QtMocHelpers::MethodData<QVariantMap(const QString &) const>(137, 2, QMC::AccessPublic, 0x80000000 | 36, {{
            { QMetaType::QString, 40 },
        }}),
        // Method 'defaultModel'
        QtMocHelpers::MethodData<QString(const QString &) const>(138, 2, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 136 },
        }}),
        // Method 'setDefaultModel'
        QtMocHelpers::MethodData<void(const QString &, const QString &, bool)>(139, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 136 }, { QMetaType::QString, 40 }, { QMetaType::Bool, 140 },
        }}),
        // Method 'setDefaultModel'
        QtMocHelpers::MethodData<void(const QString &, const QString &)>(139, 2, QMC::AccessPublic | QMC::MethodCloned, QMetaType::Void, {{
            { QMetaType::QString, 136 }, { QMetaType::QString, 40 },
        }}),
        // Method 'voicesFor'
        QtMocHelpers::MethodData<QVariantList(const QString &) const>(141, 2, QMC::AccessPublic, 0x80000000 | 91, {{
            { QMetaType::QString, 53 },
        }}),
        // Method 'addCustomProvider'
        QtMocHelpers::MethodData<bool(const QString &, const QString &, bool)>(142, 2, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 24 }, { QMetaType::QString, 143 }, { QMetaType::Bool, 144 },
        }}),
        // Method 'removeCustomProvider'
        QtMocHelpers::MethodData<void(const QString &)>(145, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 127 },
        }}),
        // Method 'addCustomModel'
        QtMocHelpers::MethodData<bool(const QString &, const QString &, const QStringList &, int, bool)>(146, 2, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 132 }, { QMetaType::QString, 147 }, { QMetaType::QStringList, 148 }, { QMetaType::Int, 149 },
            { QMetaType::Bool, 150 },
        }}),
        // Method 'removeCustomModel'
        QtMocHelpers::MethodData<void(const QString &, const QString &)>(151, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 132 }, { QMetaType::QString, 147 },
        }}),
        // Method 'templateNames'
        QtMocHelpers::MethodData<QStringList() const>(152, 2, QMC::AccessPublic, QMetaType::QStringList),
        // Method 'templateText'
        QtMocHelpers::MethodData<QString(const QString &) const>(153, 2, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 24 },
        }}),
        // Method 'templateSource'
        QtMocHelpers::MethodData<QString(const QString &) const>(154, 2, QMC::AccessPublic, QMetaType::QString, {{
            { QMetaType::QString, 24 },
        }}),
        // Method 'saveTemplate'
        QtMocHelpers::MethodData<bool(const QString &, const QString &, bool)>(155, 2, QMC::AccessPublic, QMetaType::Bool, {{
            { QMetaType::QString, 24 }, { QMetaType::QString, 18 }, { QMetaType::Bool, 156 },
        }}),
        // Method 'resetTemplate'
        QtMocHelpers::MethodData<void(const QString &, bool)>(157, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 24 }, { QMetaType::Bool, 156 },
        }}),
        // Method 'chatSend'
        QtMocHelpers::MethodData<void(const QString &)>(158, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 18 },
        }}),
        // Method 'chatConfirm'
        QtMocHelpers::MethodData<void(const QString &, bool)>(159, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 160 }, { QMetaType::Bool, 161 },
        }}),
        // Method 'chatStop'
        QtMocHelpers::MethodData<void()>(162, 2, QMC::AccessPublic, QMetaType::Void),
        // Method 'chatClear'
        QtMocHelpers::MethodData<void()>(163, 2, QMC::AccessPublic, QMetaType::Void),
        // Method 'startDictation'
        QtMocHelpers::MethodData<void(const QString &)>(164, 2, QMC::AccessPublic, QMetaType::Void, {{
            { QMetaType::QString, 17 },
        }}),
        // Method 'stopDictation'
        QtMocHelpers::MethodData<void()>(165, 2, QMC::AccessPublic, QMetaType::Void),
    };
    QtMocHelpers::UintData qt_properties {
        // property 'projectOpen'
        QtMocHelpers::PropertyData<bool>(166, QMetaType::Bool, QMC::DefaultPropertyFlags, 0),
        // property 'projectName'
        QtMocHelpers::PropertyData<QString>(167, QMetaType::QString, QMC::DefaultPropertyFlags, 0),
        // property 'projectPath'
        QtMocHelpers::PropertyData<QString>(168, QMetaType::QString, QMC::DefaultPropertyFlags, 0),
        // property 'revision'
        QtMocHelpers::PropertyData<int>(34, QMetaType::Int, QMC::DefaultPropertyFlags, 0),
        // property 'meta'
        QtMocHelpers::PropertyData<QVariantMap>(169, 0x80000000 | 36, QMC::DefaultPropertyFlags | QMC::EnumOrFlag, 0),
        // property 'vibe'
        QtMocHelpers::PropertyData<QVariantMap>(170, 0x80000000 | 36, QMC::DefaultPropertyFlags | QMC::EnumOrFlag, 0),
        // property 'characters'
        QtMocHelpers::PropertyData<QVariantList>(171, 0x80000000 | 91, QMC::DefaultPropertyFlags | QMC::EnumOrFlag, 0),
        // property 'locations'
        QtMocHelpers::PropertyData<QVariantList>(172, 0x80000000 | 91, QMC::DefaultPropertyFlags | QMC::EnumOrFlag, 0),
        // property 'performances'
        QtMocHelpers::PropertyData<QVariantList>(173, 0x80000000 | 91, QMC::DefaultPropertyFlags | QMC::EnumOrFlag, 0),
        // property 'scenes'
        QtMocHelpers::PropertyData<QVariantList>(174, 0x80000000 | 91, QMC::DefaultPropertyFlags | QMC::EnumOrFlag, 0),
        // property 'recentProjects'
        QtMocHelpers::PropertyData<QStringList>(175, QMetaType::QStringList, QMC::DefaultPropertyFlags, 1),
        // property 'lastError'
        QtMocHelpers::PropertyData<QString>(176, QMetaType::QString, QMC::DefaultPropertyFlags, 2),
        // property 'jobs'
        QtMocHelpers::PropertyData<QVariantList>(177, 0x80000000 | 91, QMC::DefaultPropertyFlags | QMC::EnumOrFlag, 3),
        // property 'activeJobs'
        QtMocHelpers::PropertyData<int>(178, QMetaType::Int, QMC::DefaultPropertyFlags, 3),
        // property 'providers'
        QtMocHelpers::PropertyData<QVariantList>(179, 0x80000000 | 91, QMC::DefaultPropertyFlags | QMC::EnumOrFlag, 4),
        // property 'models'
        QtMocHelpers::PropertyData<QVariantList>(180, 0x80000000 | 91, QMC::DefaultPropertyFlags | QMC::EnumOrFlag, 4),
        // property 'providersRevision'
        QtMocHelpers::PropertyData<int>(181, QMetaType::Int, QMC::DefaultPropertyFlags, 4),
        // property 'chatMessages'
        QtMocHelpers::PropertyData<QVariantList>(182, 0x80000000 | 91, QMC::DefaultPropertyFlags | QMC::EnumOrFlag, 5),
        // property 'chatStreaming'
        QtMocHelpers::PropertyData<QString>(183, QMetaType::QString, QMC::DefaultPropertyFlags, 5),
        // property 'chatBusy'
        QtMocHelpers::PropertyData<bool>(184, QMetaType::Bool, QMC::DefaultPropertyFlags, 5),
        // property 'chatPending'
        QtMocHelpers::PropertyData<QVariantList>(185, 0x80000000 | 91, QMC::DefaultPropertyFlags | QMC::EnumOrFlag, 5),
        // property 'chatError'
        QtMocHelpers::PropertyData<QString>(186, QMetaType::QString, QMC::DefaultPropertyFlags, 5),
        // property 'currentScene'
        QtMocHelpers::PropertyData<QString>(187, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 6),
        // property 'dictating'
        QtMocHelpers::PropertyData<bool>(188, QMetaType::Bool, QMC::DefaultPropertyFlags, 7),
        // property 'dictationField'
        QtMocHelpers::PropertyData<QString>(189, QMetaType::QString, QMC::DefaultPropertyFlags, 7),
        // property 'thumbRevision'
        QtMocHelpers::PropertyData<int>(190, QMetaType::Int, QMC::DefaultPropertyFlags, 8),
        // property 'exporting'
        QtMocHelpers::PropertyData<bool>(191, QMetaType::Bool, QMC::DefaultPropertyFlags, 9),
        // property 'exportProgress'
        QtMocHelpers::PropertyData<double>(192, QMetaType::Double, QMC::DefaultPropertyFlags, 9),
        // property 'busyEdits'
        QtMocHelpers::PropertyData<QVariantMap>(193, 0x80000000 | 36, QMC::DefaultPropertyFlags | QMC::EnumOrFlag, 10),
        // property 'ffmpegAvailable'
        QtMocHelpers::PropertyData<bool>(194, QMetaType::Bool, QMC::DefaultPropertyFlags | QMC::Constant),
        // property 'version'
        QtMocHelpers::PropertyData<QString>(195, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Constant),
        // property 'keyStorage'
        QtMocHelpers::PropertyData<QString>(196, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Constant),
        // property 'vibePresets'
        QtMocHelpers::PropertyData<QVariantList>(197, 0x80000000 | 91, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Constant),
        // property 'outfitPresets'
        QtMocHelpers::PropertyData<QVariantList>(198, 0x80000000 | 91, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Constant),
        // property 'capabilities'
        QtMocHelpers::PropertyData<QStringList>(199, QMetaType::QStringList, QMC::DefaultPropertyFlags | QMC::Constant),
    };
    QtMocHelpers::UintData qt_enums {
    };
    return QtMocHelpers::metaObjectData<Director, qt_meta_tag_ZN8director8DirectorE_t>(QMC::MetaObjectFlag{}, qt_stringData,
            qt_methods, qt_properties, qt_enums);
}
Q_CONSTINIT const QMetaObject director::Director::staticMetaObject = { {
    QMetaObject::SuperData::link<QObject::staticMetaObject>(),
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN8director8DirectorE_t>.stringdata,
    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN8director8DirectorE_t>.data,
    qt_static_metacall,
    nullptr,
    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN8director8DirectorE_t>.metaTypes,
    nullptr
} };

void director::Director::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<Director *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0: _t->projectChanged(); break;
        case 1: _t->recentProjectsChanged(); break;
        case 2: _t->lastErrorChanged(); break;
        case 3: _t->jobsChanged(); break;
        case 4: _t->providersChanged(); break;
        case 5: _t->chatChanged(); break;
        case 6: _t->currentSceneChanged(); break;
        case 7: _t->dictationChanged(); break;
        case 8: _t->thumbnailsChanged(); break;
        case 9: _t->exportChanged(); break;
        case 10: _t->busyEditsChanged(); break;
        case 11: _t->toast((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2]))); break;
        case 12: _t->transcriptionReady((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2]))); break;
        case 13: _t->jobCompleted((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<bool>>(_a[2]))); break;
        case 14: { bool _r = _t->newProject((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 15: { bool _r = _t->openProject((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 16: _t->closeProject(); break;
        case 17: _t->forgetRecent((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 18: { QString _r = _t->url((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 19: { QString _r = _t->localPath((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 20: { QString _r = _t->thumbnail((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<int>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 21: { QString _r = _t->thumbnail((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 22: { QVariantMap _r = _t->probe((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 23: _t->revealInFileManager((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 24: _t->setProjectSetting((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QVariant>>(_a[2]))); break;
        case 25: _t->setVibeText((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 26: _t->addVibeRef((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 27: _t->removeVibeRef((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 28: { QString _r = _t->addCharacter((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 29: _t->updateCharacter((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QVariantMap>>(_a[2]))); break;
        case 30: _t->removeCharacter((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 31: { QVariantMap _r = _t->composeCharacterSheet((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 32: { QVariantMap _r = _t->composeCharacterSheet((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 33: { QString _r = _t->generateCharacterSheet((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 34: { QString _r = _t->generateCharacterSheet((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 35: { QString _r = _t->generateCharacterSheet((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 36: _t->setCharacterSheet((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2]))); break;
        case 37: _t->importCharacterSheet((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2]))); break;
        case 38: _t->addCharacterInspiration((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2]))); break;
        case 39: _t->removeCharacterImage((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2]))); break;
        case 40: { QString _r = _t->addOutfit((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 41: _t->updateOutfit((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QVariantMap>>(_a[3]))); break;
        case 42: _t->removeOutfit((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2]))); break;
        case 43: { QVariantMap _r = _t->composeOutfitSheet((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 44: { QVariantMap _r = _t->composeOutfitSheet((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 45: { QString _r = _t->generateOutfitSheet((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[4])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 46: { QString _r = _t->generateOutfitSheet((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 47: { QString _r = _t->generateOutfitSheet((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 48: _t->setOutfitSheet((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3]))); break;
        case 49: _t->importOutfitSheet((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3]))); break;
        case 50: _t->removeOutfitImage((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3]))); break;
        case 51: { QString _r = _t->addLocation((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 52: _t->updateLocation((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QVariantMap>>(_a[2]))); break;
        case 53: _t->removeLocation((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 54: { QVariantMap _r = _t->composeLocationImage((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 55: { QVariantMap _r = _t->composeLocationImage((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 56: { QString _r = _t->generateLocationImage((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 57: { QString _r = _t->generateLocationImage((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 58: { QString _r = _t->generateLocationImage((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 59: _t->importLocationRef((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2]))); break;
        case 60: _t->removeLocationRef((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2]))); break;
        case 61: { QString _r = _t->addPerformance((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 62: { QString _r = _t->newRecordingPath();
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 63: _t->updatePerformance((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QVariantMap>>(_a[2]))); break;
        case 64: _t->removePerformance((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 65: _t->extractPerformanceFrames((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<int>>(_a[2]))); break;
        case 66: _t->extractPerformanceFrames((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 67: { QString _r = _t->addScene((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 68: _t->updateScene((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QVariantMap>>(_a[2]))); break;
        case 69: _t->removeScene((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 70: _t->moveScene((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<int>>(_a[2]))); break;
        case 71: { QVariantList _r = _t->mentionSuggestions((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QVariantList*>(_a[0]) = std::move(_r); }  break;
        case 72: { QVariantList _r = _t->resolveCast((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QVariantList*>(_a[0]) = std::move(_r); }  break;
        case 73: { QVariantMap _r = _t->composeScene((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 74: { QVariantMap _r = _t->composeScene((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 75: { QString _r = _t->generateTake((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 76: { QString _r = _t->generateTake((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 77: { QString _r = _t->generateTake((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 78: _t->selectTake((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2]))); break;
        case 79: _t->removeTake((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2]))); break;
        case 80: _t->importTake((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2]))); break;
        case 81: _t->updateTake((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QVariantMap>>(_a[3]))); break;
        case 82: { QString _r = _t->generateVoiceLine((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<int>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 83: { QString _r = _t->generateVoiceLine((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<int>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 84: { QString _r = _t->createEdit((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 85: _t->updateEdit((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QVariantMap>>(_a[3]))); break;
        case 86: _t->removeEdit((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2]))); break;
        case 87: { QVariantList _r = _t->grayboxBoxesAt((*reinterpret_cast<std::add_pointer_t<QVariantList>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<double>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QVariantList*>(_a[0]) = std::move(_r); }  break;
        case 88: { QVariantList _r = _t->grayboxSetKey((*reinterpret_cast<std::add_pointer_t<QVariantList>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<double>>(_a[3])),(*reinterpret_cast<std::add_pointer_t<double>>(_a[4])),(*reinterpret_cast<std::add_pointer_t<double>>(_a[5])),(*reinterpret_cast<std::add_pointer_t<double>>(_a[6])),(*reinterpret_cast<std::add_pointer_t<double>>(_a[7])));
            if (_a[0]) *reinterpret_cast<QVariantList*>(_a[0]) = std::move(_r); }  break;
        case 89: { QVariantList _r = _t->grayboxRemoveKey((*reinterpret_cast<std::add_pointer_t<QVariantList>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<double>>(_a[3])));
            if (_a[0]) *reinterpret_cast<QVariantList*>(_a[0]) = std::move(_r); }  break;
        case 90: { QVariantList _r = _t->grayboxAddTrack((*reinterpret_cast<std::add_pointer_t<QVariantList>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<double>>(_a[3])));
            if (_a[0]) *reinterpret_cast<QVariantList*>(_a[0]) = std::move(_r); }  break;
        case 91: _t->renderEdit((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<bool>>(_a[3])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[4])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[5]))); break;
        case 92: _t->renderEdit((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<bool>>(_a[3])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[4]))); break;
        case 93: _t->renderEdit((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<bool>>(_a[3]))); break;
        case 94: { QVariantMap _r = _t->composeEdit((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[3])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 95: { QVariantMap _r = _t->composeEdit((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 96: { QVariantList _r = _t->timeline();
            if (_a[0]) *reinterpret_cast<QVariantList*>(_a[0]) = std::move(_r); }  break;
        case 97: _t->exportTimeline((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 98: _t->cancelExport(); break;
        case 99: _t->cancelJob((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 100: _t->retryJob((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 101: _t->removeJob((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 102: _t->clearFinishedJobs(); break;
        case 103: _t->setApiKey((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2]))); break;
        case 104: { bool _r = _t->hasApiKey((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 105: _t->refreshModels(); break;
        case 106: { QVariantList _r = _t->modelsFor((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QVariantList*>(_a[0]) = std::move(_r); }  break;
        case 107: { QVariantMap _r = _t->modelInfo((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QVariantMap*>(_a[0]) = std::move(_r); }  break;
        case 108: { QString _r = _t->defaultModel((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 109: _t->setDefaultModel((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<bool>>(_a[3]))); break;
        case 110: _t->setDefaultModel((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2]))); break;
        case 111: { QVariantList _r = _t->voicesFor((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QVariantList*>(_a[0]) = std::move(_r); }  break;
        case 112: { bool _r = _t->addCustomProvider((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<bool>>(_a[3])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 113: _t->removeCustomProvider((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 114: { bool _r = _t->addCustomModel((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<QStringList>>(_a[3])),(*reinterpret_cast<std::add_pointer_t<int>>(_a[4])),(*reinterpret_cast<std::add_pointer_t<bool>>(_a[5])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 115: _t->removeCustomModel((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2]))); break;
        case 116: { QStringList _r = _t->templateNames();
            if (_a[0]) *reinterpret_cast<QStringList*>(_a[0]) = std::move(_r); }  break;
        case 117: { QString _r = _t->templateText((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 118: { QString _r = _t->templateSource((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0]) *reinterpret_cast<QString*>(_a[0]) = std::move(_r); }  break;
        case 119: { bool _r = _t->saveTemplate((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])),(*reinterpret_cast<std::add_pointer_t<bool>>(_a[3])));
            if (_a[0]) *reinterpret_cast<bool*>(_a[0]) = std::move(_r); }  break;
        case 120: _t->resetTemplate((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<bool>>(_a[2]))); break;
        case 121: _t->chatSend((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 122: _t->chatConfirm((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),(*reinterpret_cast<std::add_pointer_t<bool>>(_a[2]))); break;
        case 123: _t->chatStop(); break;
        case 124: _t->chatClear(); break;
        case 125: _t->startDictation((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1]))); break;
        case 126: _t->stopDictation(); break;
        default: ;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (Director::*)()>(_a, &Director::projectChanged, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (Director::*)()>(_a, &Director::recentProjectsChanged, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (Director::*)()>(_a, &Director::lastErrorChanged, 2))
            return;
        if (QtMocHelpers::indexOfMethod<void (Director::*)()>(_a, &Director::jobsChanged, 3))
            return;
        if (QtMocHelpers::indexOfMethod<void (Director::*)()>(_a, &Director::providersChanged, 4))
            return;
        if (QtMocHelpers::indexOfMethod<void (Director::*)()>(_a, &Director::chatChanged, 5))
            return;
        if (QtMocHelpers::indexOfMethod<void (Director::*)()>(_a, &Director::currentSceneChanged, 6))
            return;
        if (QtMocHelpers::indexOfMethod<void (Director::*)()>(_a, &Director::dictationChanged, 7))
            return;
        if (QtMocHelpers::indexOfMethod<void (Director::*)()>(_a, &Director::thumbnailsChanged, 8))
            return;
        if (QtMocHelpers::indexOfMethod<void (Director::*)()>(_a, &Director::exportChanged, 9))
            return;
        if (QtMocHelpers::indexOfMethod<void (Director::*)()>(_a, &Director::busyEditsChanged, 10))
            return;
        if (QtMocHelpers::indexOfMethod<void (Director::*)(const QString & , const QString & )>(_a, &Director::toast, 11))
            return;
        if (QtMocHelpers::indexOfMethod<void (Director::*)(const QString & , const QString & )>(_a, &Director::transcriptionReady, 12))
            return;
        if (QtMocHelpers::indexOfMethod<void (Director::*)(const QString & , bool )>(_a, &Director::jobCompleted, 13))
            return;
    }
    if (_c == QMetaObject::ReadProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0: *reinterpret_cast<bool*>(_v) = _t->projectOpen(); break;
        case 1: *reinterpret_cast<QString*>(_v) = _t->projectName(); break;
        case 2: *reinterpret_cast<QString*>(_v) = _t->projectPath(); break;
        case 3: *reinterpret_cast<int*>(_v) = _t->revision(); break;
        case 4: *reinterpret_cast<QVariantMap*>(_v) = _t->meta(); break;
        case 5: *reinterpret_cast<QVariantMap*>(_v) = _t->vibe(); break;
        case 6: *reinterpret_cast<QVariantList*>(_v) = _t->characters(); break;
        case 7: *reinterpret_cast<QVariantList*>(_v) = _t->locations(); break;
        case 8: *reinterpret_cast<QVariantList*>(_v) = _t->performances(); break;
        case 9: *reinterpret_cast<QVariantList*>(_v) = _t->scenes(); break;
        case 10: *reinterpret_cast<QStringList*>(_v) = _t->recentProjects(); break;
        case 11: *reinterpret_cast<QString*>(_v) = _t->lastError(); break;
        case 12: *reinterpret_cast<QVariantList*>(_v) = _t->jobs(); break;
        case 13: *reinterpret_cast<int*>(_v) = _t->activeJobs(); break;
        case 14: *reinterpret_cast<QVariantList*>(_v) = _t->providers(); break;
        case 15: *reinterpret_cast<QVariantList*>(_v) = _t->models(); break;
        case 16: *reinterpret_cast<int*>(_v) = _t->providersRevision(); break;
        case 17: *reinterpret_cast<QVariantList*>(_v) = _t->chatMessages(); break;
        case 18: *reinterpret_cast<QString*>(_v) = _t->chatStreaming(); break;
        case 19: *reinterpret_cast<bool*>(_v) = _t->chatBusy(); break;
        case 20: *reinterpret_cast<QVariantList*>(_v) = _t->chatPending(); break;
        case 21: *reinterpret_cast<QString*>(_v) = _t->chatError(); break;
        case 22: *reinterpret_cast<QString*>(_v) = _t->currentScene(); break;
        case 23: *reinterpret_cast<bool*>(_v) = _t->dictating(); break;
        case 24: *reinterpret_cast<QString*>(_v) = _t->dictationField(); break;
        case 25: *reinterpret_cast<int*>(_v) = _t->thumbRevision(); break;
        case 26: *reinterpret_cast<bool*>(_v) = _t->exporting(); break;
        case 27: *reinterpret_cast<double*>(_v) = _t->exportProgress(); break;
        case 28: *reinterpret_cast<QVariantMap*>(_v) = _t->busyEdits(); break;
        case 29: *reinterpret_cast<bool*>(_v) = _t->ffmpegAvailable(); break;
        case 30: *reinterpret_cast<QString*>(_v) = _t->version(); break;
        case 31: *reinterpret_cast<QString*>(_v) = _t->keyStorage(); break;
        case 32: *reinterpret_cast<QVariantList*>(_v) = _t->vibePresets(); break;
        case 33: *reinterpret_cast<QVariantList*>(_v) = _t->outfitPresets(); break;
        case 34: *reinterpret_cast<QStringList*>(_v) = _t->capabilities(); break;
        default: break;
        }
    }
    if (_c == QMetaObject::WriteProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 22: _t->setCurrentScene(*reinterpret_cast<QString*>(_v)); break;
        default: break;
        }
    }
}

const QMetaObject *director::Director::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *director::Director::qt_metacast(const char *_clname)
{
    if (!_clname) return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN8director8DirectorE_t>.strings))
        return static_cast<void*>(this);
    return QObject::qt_metacast(_clname);
}

int director::Director::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 127)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 127;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 127)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 127;
    }
    if (_c == QMetaObject::ReadProperty || _c == QMetaObject::WriteProperty
            || _c == QMetaObject::ResetProperty || _c == QMetaObject::BindableProperty
            || _c == QMetaObject::RegisterPropertyMetaType) {
        qt_static_metacall(this, _c, _id, _a);
        _id -= 35;
    }
    return _id;
}

// SIGNAL 0
void director::Director::projectChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}

// SIGNAL 1
void director::Director::recentProjectsChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 1, nullptr);
}

// SIGNAL 2
void director::Director::lastErrorChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 2, nullptr);
}

// SIGNAL 3
void director::Director::jobsChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 3, nullptr);
}

// SIGNAL 4
void director::Director::providersChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 4, nullptr);
}

// SIGNAL 5
void director::Director::chatChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 5, nullptr);
}

// SIGNAL 6
void director::Director::currentSceneChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 6, nullptr);
}

// SIGNAL 7
void director::Director::dictationChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 7, nullptr);
}

// SIGNAL 8
void director::Director::thumbnailsChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 8, nullptr);
}

// SIGNAL 9
void director::Director::exportChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 9, nullptr);
}

// SIGNAL 10
void director::Director::busyEditsChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 10, nullptr);
}

// SIGNAL 11
void director::Director::toast(const QString & _t1, const QString & _t2)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 11, nullptr, _t1, _t2);
}

// SIGNAL 12
void director::Director::transcriptionReady(const QString & _t1, const QString & _t2)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 12, nullptr, _t1, _t2);
}

// SIGNAL 13
void director::Director::jobCompleted(const QString & _t1, bool _t2)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 13, nullptr, _t1, _t2);
}
QT_WARNING_POP
