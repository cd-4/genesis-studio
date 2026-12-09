// SPDX-License-Identifier: MIT
#pragma once

#include <QJsonObject>
#include <QElapsedTimer>
#include <QObject>
#include <QHash>
#include <QSet>
#include <QTimer>
#include <QPointer>
#include <QHash>
#include <QPair>
#include <QSet>
#include <QStringList>
#include <QVariant>

#include "../media/mediaservice.h" // complete type needed for QPointer<MediaTask> on Qt 6.8

class QNetworkAccessManager;
class QMediaCaptureSession;
class QMediaRecorder;
class QAudioInput;

namespace director {

class ScrollSpeed;

class ChatSession;
class Job;
class JobQueue;
class MediaService;
class MediaTask;
class Project;
class PromptComposer;
class ProviderRegistry;
class SecretStore;
class TemplateStore;
struct PromptBundle;
struct ModelLimits;

// The single object QML talks to (registered as the `App` singleton). It wires the project,
// prompt composer, providers, job queue, media tools and chat together, and turns finished
// jobs into project assets.
class Director : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool projectOpen READ projectOpen NOTIFY projectChanged)
    Q_PROPERTY(QString projectName READ projectName NOTIFY projectChanged)
    Q_PROPERTY(QString projectPath READ projectPath NOTIFY projectChanged)
    Q_PROPERTY(int revision READ revision NOTIFY projectChanged)
    Q_PROPERTY(QVariantMap meta READ meta NOTIFY projectChanged)
    Q_PROPERTY(QVariantMap vibe READ vibe NOTIFY projectChanged)
    Q_PROPERTY(QVariantList characters READ characters NOTIFY projectChanged)
    Q_PROPERTY(QVariantList locations READ locations NOTIFY projectChanged)
    Q_PROPERTY(QVariantList performances READ performances NOTIFY projectChanged)
    Q_PROPERTY(QVariantList scenes READ scenes NOTIFY projectChanged)
    Q_PROPERTY(QString projectsLocation READ projectsLocation NOTIFY projectsLocationChanged)
    Q_PROPERTY(QVariantList recentProjects READ recentProjects NOTIFY recentProjectsChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

    Q_PROPERTY(QVariantList jobs READ jobs NOTIFY jobsChanged)
    Q_PROPERTY(int activeJobs READ activeJobs NOTIFY jobsChanged)

    Q_PROPERTY(QVariantList providers READ providers NOTIFY providersChanged)
    // Balances of the linked services, most used first: {id, name, supported, uses, text, detail,
    // error, low, loading}. `text` is short ("$12.34", "4,200 credits").
    Q_PROPERTY(QVariantList balances READ balances NOTIFY balancesChanged)
    Q_PROPERTY(QVariantList models READ models NOTIFY providersChanged)
    Q_PROPERTY(int providersRevision READ providersRevision NOTIFY providersChanged)

    Q_PROPERTY(QVariantList chatMessages READ chatMessages NOTIFY chatChanged)
    Q_PROPERTY(QString chatStreaming READ chatStreaming NOTIFY chatChanged)
    Q_PROPERTY(bool chatBusy READ chatBusy NOTIFY chatChanged)
    Q_PROPERTY(QVariantList chatPending READ chatPending NOTIFY chatChanged)
    Q_PROPERTY(QString chatError READ chatError NOTIFY chatChanged)
    Q_PROPERTY(QString currentScene READ currentScene WRITE setCurrentScene NOTIFY currentSceneChanged)

    Q_PROPERTY(bool dictating READ dictating NOTIFY dictationChanged)
    Q_PROPERTY(QString dictationField READ dictationField NOTIFY dictationChanged)

    Q_PROPERTY(int thumbRevision READ thumbRevision NOTIFY thumbnailsChanged)
    Q_PROPERTY(bool exporting READ exporting NOTIFY exportChanged)
    Q_PROPERTY(double exportProgress READ exportProgress NOTIFY exportChanged)
    Q_PROPERTY(QVariantMap busyEdits READ busyEdits NOTIFY busyEditsChanged)

    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    Q_PROPERTY(QString undoLabel READ undoLabel NOTIFY historyChanged)
    Q_PROPERTY(QString redoLabel READ redoLabel NOTIFY historyChanged)

    Q_PROPERTY(bool ffmpegAvailable READ ffmpegAvailable CONSTANT)
    Q_PROPERTY(double scrollSpeed READ scrollSpeed WRITE setScrollSpeed NOTIFY scrollSpeedChanged)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString keyStorage READ keyStorage CONSTANT)
    Q_PROPERTY(QVariantList vibePresets READ vibePresets CONSTANT)
    Q_PROPERTY(QVariantList outfitPresets READ outfitPresets CONSTANT)
    Q_PROPERTY(QStringList capabilities READ capabilities CONSTANT)

public:
    // `configDir` holds providers.json and user templates (tests pass a temp dir).
    explicit Director(const QString &configDir = {}, QObject *parent = nullptr);
    ~Director() override;

    // ---- accessors for the core (tests, main.cpp)
    Project *project() const { return m_project; }
    ProviderRegistry *registry() const { return m_registry; }
    JobQueue *jobQueue() const { return m_jobs; }
    ChatSession *chat() const { return m_chat; }
    MediaService *media() const { return m_media; }
    SecretStore *secrets() const { return m_secrets; }

    // ---- properties
    bool projectOpen() const;
    QString projectName() const;
    QString projectPath() const;
    int revision() const { return m_revision; }
    QVariantMap meta() const;
    QVariantMap vibe() const;
    QVariantList characters() const;
    QVariantList locations() const;
    QVariantList performances() const;
    QVariantList scenes() const;
    QVariantList recentProjects() const;
    double scrollSpeed() const;
    void setScrollSpeed(double factor);
    QString lastError() const { return m_lastError; }
    QVariantList jobs() const;
    int activeJobs() const;
    QVariantList providers() const;
    QVariantList models() const;
    int providersRevision() const { return m_providersRevision; }
    QVariantList chatMessages() const;
    QString chatStreaming() const;
    bool chatBusy() const;
    QVariantList chatPending() const;
    QString chatError() const;
    QString currentScene() const { return m_currentScene; }
    void setCurrentScene(const QString &s);
    bool dictating() const { return m_recorder != nullptr && m_dictating; }
    QString dictationField() const { return m_dictationField; }
    int thumbRevision() const { return m_thumbRevision; }
    bool exporting() const { return m_exportTask != nullptr; }
    double exportProgress() const { return m_exportProgress; }
    QVariantMap busyEdits() const { return m_busyEdits; }
    bool canUndo() const;
    bool canRedo() const;
    QString undoLabel() const;
    QString redoLabel() const;
    bool ffmpegAvailable() const;
    QString version() const;
    QString keyStorage() const;
    QVariantList vibePresets() const;
    QVariantList outfitPresets() const;
    QStringList capabilities() const;

    // ---- project
    // Creates a new folder for the project inside `parentFolder`, named after the project
    // ("My Film", or "My Film 2" if that exists), and opens it.
    Q_INVOKABLE bool newProject(const QString &parentFolder, const QString &name);
    // The folder newProject would create.
    Q_INVOKABLE QString projectFolderFor(const QString &parentFolder, const QString &name) const;
    // Creates a project in exactly `dir` (used by tests and the demo).
    bool createProjectAt(const QString &dir, const QString &name);
    // Where new projects go by default: the last location used, else ~/Videos.
    QString projectsLocation() const;
    Q_INVOKABLE bool openProject(const QString &folder);
    Q_INVOKABLE void closeProject();
    Q_INVOKABLE void forgetRecent(const QString &path);
    Q_INVOKABLE QString url(const QString &relOrAbs) const;    // file:// URL for QML
    Q_INVOKABLE QString localPath(const QString &url) const;   // file URL -> local path
    Q_INVOKABLE QString thumbnail(const QString &videoRel, int revision = 0);
    Q_INVOKABLE QVariantMap probe(const QString &rel) const;
    Q_INVOKABLE void revealInFileManager(const QString &rel) const;
    Q_INVOKABLE void setProjectSetting(const QString &key, const QVariant &value);

    // ---- vibe
    Q_INVOKABLE void setProjectName(const QString &name);
    Q_INVOKABLE void setVibeText(const QString &text);
    Q_INVOKABLE void addVibeRef(const QString &fileUrl);
    Q_INVOKABLE void removeVibeRef(const QString &rel);

    // ---- characters / outfits
    Q_INVOKABLE QString addCharacter(const QString &name);
    Q_INVOKABLE void updateCharacter(const QString &slug, const QVariantMap &fields);
    Q_INVOKABLE void removeCharacter(const QString &slug);
    Q_INVOKABLE QVariantMap composeCharacterSheet(const QString &slug, const QString &modelKey = {});
    Q_INVOKABLE QString generateCharacterSheet(const QString &slug, const QString &modelKey = {}, const QString &promptOverride = {});
    Q_INVOKABLE void setCharacterSheet(const QString &slug, const QString &rel);
    Q_INVOKABLE void importCharacterSheet(const QString &slug, const QString &fileUrl);
    Q_INVOKABLE void addCharacterInspiration(const QString &slug, const QString &fileUrl);
    Q_INVOKABLE void removeCharacterImage(const QString &slug, const QString &rel);

    Q_INVOKABLE QString addOutfit(const QString &character, const QString &name, const QString &prompt);
    Q_INVOKABLE void updateOutfit(const QString &character, const QString &slug, const QVariantMap &fields);
    Q_INVOKABLE void removeOutfit(const QString &character, const QString &slug);
    Q_INVOKABLE QVariantMap composeOutfitSheet(const QString &character, const QString &outfit, const QString &modelKey = {});
    Q_INVOKABLE QString generateOutfitSheet(const QString &character, const QString &outfit, const QString &modelKey = {}, const QString &promptOverride = {});
    Q_INVOKABLE void setOutfitSheet(const QString &character, const QString &outfit, const QString &rel);
    Q_INVOKABLE void importOutfitSheet(const QString &character, const QString &outfit, const QString &fileUrl);
    Q_INVOKABLE void removeOutfitImage(const QString &character, const QString &outfit, const QString &rel);

    // ---- locations
    Q_INVOKABLE QString addLocation(const QString &name);
    Q_INVOKABLE void updateLocation(const QString &slug, const QVariantMap &fields);
    Q_INVOKABLE void removeLocation(const QString &slug);
    Q_INVOKABLE QVariantMap composeLocationImage(const QString &slug, const QString &modelKey = {});
    Q_INVOKABLE QString generateLocationImage(const QString &slug, const QString &modelKey = {}, const QString &promptOverride = {});
    Q_INVOKABLE void importLocationRef(const QString &slug, const QString &fileUrl);
    Q_INVOKABLE void removeLocationRef(const QString &slug, const QString &rel);

    // ---- performances
    Q_INVOKABLE QString addPerformance(const QString &name, const QString &fileUrl);
    Q_INVOKABLE QString newRecordingPath() const; // where the webcam recorder should write
    Q_INVOKABLE void updatePerformance(const QString &slug, const QVariantMap &fields);
    Q_INVOKABLE void removePerformance(const QString &slug);
    Q_INVOKABLE void extractPerformanceFrames(const QString &slug, int count = 4);

    // ---- scenes and takes
    Q_INVOKABLE QString addScene(const QString &title);
    Q_INVOKABLE void updateScene(const QString &slug, const QVariantMap &fields);
    Q_INVOKABLE void removeScene(const QString &slug);
    Q_INVOKABLE void moveScene(const QString &slug, int index);
    Q_INVOKABLE QVariantList mentionSuggestions(const QString &prefix) const;
    Q_INVOKABLE QVariantList resolveCast(const QString &scene) const;
    // `cut` empty = the cut being worked on.
    Q_INVOKABLE QVariantMap composeScene(const QString &scene, const QString &modelKey = {}, const QString &cut = {});
    Q_INVOKABLE QString generateTake(const QString &scene, const QString &modelKey = {}, const QString &promptOverride = {},
                                     const QString &cut = {});
    // Shows the take and makes it the chosen take of its cut.
    Q_INVOKABLE void selectTake(const QString &scene, const QString &take);
    QVariantList balances() const;
    Q_INVOKABLE void refreshBalances();
    // Brings up what a job made (or is making): selects the take, scene, character or location and
    // returns where to show it: {section: "scenes"|"characters"|"locations", scene, take, edit,
    // character, location}. Empty when the job's result is no longer in the project.
    Q_INVOKABLE QVariantMap revealJob(const QString &jobId);
    // Cuts: the shots a scene is made of, each with its own takes (see SceneCuts).
    Q_INVOKABLE QString addCut(const QString &scene, const QString &afterCut = {});
    // Moves a take out of its cut into a new cut right after it, where it is the chosen take, so
    // two takes of one shot can both play (each with its own trim). Returns the new cut's id.
    Q_INVOKABLE QString takeToCut(const QString &scene, const QString &take);
    Q_INVOKABLE void updateCut(const QString &scene, const QString &cut, const QVariantMap &fields);
    Q_INVOKABLE void removeCut(const QString &scene, const QString &cut);
    Q_INVOKABLE void moveCut(const QString &scene, const QString &cut, int index);
    Q_INVOKABLE void selectCut(const QString &scene, const QString &cut);
    Q_INVOKABLE QVariantList sceneCuts(const QString &scene) const;
    Q_INVOKABLE void removeTake(const QString &scene, const QString &take);
    Q_INVOKABLE void importTake(const QString &scene, const QString &fileUrl);
    Q_INVOKABLE void updateTake(const QString &scene, const QString &take, const QVariantMap &fields);
    // Trims a take to [in, out] seconds of its video (out < 0 = to the end; 0 and -1 clear the trim).
    // The scene plays the trimmed part; sequence clips still on the old trim follow it.
    Q_INVOKABLE void trimTake(const QString &scene, const QString &take, double in, double out);
    Q_INVOKABLE QString generateVoiceLine(const QString &scene, int dialogueIndex, const QString &modelKey = {});

    // ---- the cut: clips (ranges of takes) that make up a scene
    Q_INVOKABLE QVariantList sceneClips(const QString &scene) const;
    Q_INVOKABLE QString addClip(const QString &scene, const QString &take);
    Q_INVOKABLE void splitClip(const QString &scene, const QString &clipId, double sourceTime);
    Q_INVOKABLE void trimClip(const QString &scene, const QString &clipId, double in, double out);
    Q_INVOKABLE void moveClip(const QString &scene, const QString &clipId, int index);
    Q_INVOKABLE void removeClip(const QString &scene, const QString &clipId);
    Q_INVOKABLE void resetCut(const QString &scene);

    // ---- continuity: extend a take, first/last frame control
    Q_INVOKABLE QVariantMap composeExtend(const QString &scene, const QString &take, const QString &instruction,
                                          const QString &modelKey = {});
    Q_INVOKABLE QString extendTake(const QString &scene, const QString &take, const QString &instruction,
                                   int duration = 5, const QString &modelKey = {}, const QString &promptOverride = {});
    // which: "first" or "last". rel empty clears it.
    // First/last frame of a cut (`cut` empty = the cut being worked on).
    Q_INVOKABLE void setSceneFrame(const QString &scene, const QString &which, const QString &rel, const QString &cut = {});
    Q_INVOKABLE QString grabFrame(const QString &scene, const QString &take, double time);
    Q_INVOKABLE bool useLastFrameOfPreviousScene(const QString &scene);
    // The last frame of the previous cut's chosen take becomes this cut's first frame.
    Q_INVOKABLE bool useLastFrameOfPreviousCut(const QString &scene, const QString &cut = {});
    Q_INVOKABLE void importSceneFrame(const QString &scene, const QString &which, const QString &fileUrl);
    // Grabs the frame at `time` of `take` as the first frame of the cut after the take's cut.
    Q_INVOKABLE bool frameToNextCut(const QString &scene, const QString &take, double time);

    // ---- undo / redo
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();

    // ---- graybox edits
    Q_INVOKABLE QString createEdit(const QString &scene, const QString &take);
    Q_INVOKABLE void updateEdit(const QString &scene, const QString &edit, const QVariantMap &fields);
    Q_INVOKABLE void removeEdit(const QString &scene, const QString &edit);
    Q_INVOKABLE QVariantList grayboxBoxesAt(const QVariantList &tracks, double t) const;
    Q_INVOKABLE QVariantList grayboxSetKey(const QVariantList &tracks, const QString &trackId, double t,
                                           double x, double y, double w, double h) const;
    Q_INVOKABLE QVariantList grayboxRemoveKey(const QVariantList &tracks, const QString &trackId, double t) const;
    Q_INVOKABLE QVariantList grayboxAddTrack(const QVariantList &tracks, const QString &mode, double t,
                                             const QString &shape = QStringLiteral("rect")) const;
    // points: [x0, y0, x1, y1, ...] normalized to the frame; radius: fraction of the frame width.
    Q_INVOKABLE QVariantList grayboxAddStroke(const QVariantList &tracks, const QString &trackId, double t,
                                              const QVariantList &points, double radius) const;
    Q_INVOKABLE QVariantList grayboxClearStrokes(const QVariantList &tracks, const QString &trackId) const;
    Q_INVOKABLE void renderEdit(const QString &scene, const QString &edit, bool submit, const QString &modelKey = {},
                                const QString &promptOverride = {});
    Q_INVOKABLE QVariantMap composeEdit(const QString &scene, const QString &edit, const QString &modelKey = {});
    // A section edit's result waits on the edit ("result") for review. Approving stitches it into
    // the take in place of the section, as a new take; discarding drops it.
    Q_INVOKABLE void approveEdit(const QString &scene, const QString &edit);
    Q_INVOKABLE void discardEditResult(const QString &scene, const QString &edit);
    // The edited sections of `take`'s original: [{in, out (base time), start, end (this take's
    // time), options: [{edit, label}] ("" = original), chosen}].
    Q_INVOKABLE QVariantList takeSections(const QString &scene, const QString &take) const;
    // Shows `edit` ("" = the original) for the section starting at `sectionIn`, selecting (or
    // stitching) the take with that combination.
    Q_INVOKABLE void chooseSection(const QString &scene, const QString &take, double sectionIn, const QString &edit);

    // ---- timeline
    Q_INVOKABLE QVariantList timeline() const;
    Q_INVOKABLE void exportTimeline(const QString &fileUrl);
    // Every clip as its own file (01-opening-1.mp4, ...) for finishing in another editor.
    Q_INVOKABLE void exportClips(const QString &folderUrl);
    Q_INVOKABLE void cancelExport();

    // ---- jobs
    Q_INVOKABLE void cancelJob(const QString &id);
    Q_INVOKABLE void retryJob(const QString &id);
    Q_INVOKABLE void removeJob(const QString &id);
    Q_INVOKABLE void clearFinishedJobs();

    // ---- providers, models, preferences
    Q_INVOKABLE void setApiKey(const QString &providerId, const QString &key);
    Q_INVOKABLE bool hasApiKey(const QString &providerId) const;
    Q_INVOKABLE void refreshModels();
    Q_INVOKABLE QVariantList modelsFor(const QString &capability) const;
    Q_INVOKABLE QVariantMap modelInfo(const QString &key) const;
    // The clip length `modelKey` makes for a request of `seconds` (see ModelInfo::fitDuration).
    Q_INVOKABLE int fitDuration(const QString &modelKey, int seconds) const;
    // The longest clip `modelKey` makes (15 s if it does not say).
    Q_INVOKABLE int maxDuration(const QString &modelKey) const;
    Q_INVOKABLE QString defaultModel(const QString &capability) const;
    Q_INVOKABLE void setDefaultModel(const QString &capability, const QString &key, bool projectOnly = false);
    Q_INVOKABLE QVariantList voicesFor(const QString &modelKey) const;
    Q_INVOKABLE bool addCustomProvider(const QString &name, const QString &baseUrl, bool needsKey);
    Q_INVOKABLE void removeCustomProvider(const QString &id);
    Q_INVOKABLE bool addCustomModel(const QString &providerId, const QString &modelId, const QStringList &caps,
                                    int maxRefImages, bool acceptsRefVideo);
    Q_INVOKABLE void removeCustomModel(const QString &providerId, const QString &modelId);

    Q_INVOKABLE QStringList templateNames() const;
    Q_INVOKABLE QString templateText(const QString &name) const;
    Q_INVOKABLE QString templateSource(const QString &name) const;
    Q_INVOKABLE bool saveTemplate(const QString &name, const QString &text, bool perProject);
    Q_INVOKABLE void resetTemplate(const QString &name, bool perProject);

    // ---- MCP servers (Artlist and others)
    Q_INVOKABLE void mcpSignIn(const QString &providerId);
    Q_INVOKABLE void mcpSignOut(const QString &providerId);
    Q_INVOKABLE void mcpSetToken(const QString &providerId, const QString &token);
    Q_INVOKABLE bool addMcpServer(const QString &name, const QString &url);
    Q_INVOKABLE void removeMcpServer(const QString &providerId);

    // ---- chat
    Q_INVOKABLE void chatSend(const QString &text);
    Q_INVOKABLE void chatConfirm(const QString &callId, bool approve);
    Q_INVOKABLE void chatStop();
    Q_INVOKABLE void chatClear();

    // ---- dictation (speech to text into a field)
    Q_INVOKABLE void startDictation(const QString &field);
    Q_INVOKABLE void stopDictation();

    // Runs a chat tool directly (also used by tests).
    QJsonObject runTool(const QString &name, const QJsonObject &args);
    static QJsonArray chatTools();
    // Tools of signed-in MCP servers, named mcp_<server>__<tool>.
    QJsonArray mcpChatTools();

signals:
    void projectChanged();
    void recentProjectsChanged();
    void projectsLocationChanged();
    void scrollSpeedChanged();
    void lastErrorChanged();
    void jobsChanged();
    void providersChanged();
    void balancesChanged();
    void chatChanged();
    void currentSceneChanged();
    void dictationChanged();
    void thumbnailsChanged();
    void exportChanged();
    void busyEditsChanged();
    void historyChanged();
    void toast(const QString &message, const QString &kind);
    void transcriptionReady(const QString &field, const QString &text);
    void jobCompleted(const QString &jobId, bool ok);

private:
    void setError(const QString &e);
    void addRecent(const QString &path);
    QElapsedTimer m_lastRecentTouch;
    ScrollSpeed *m_scroll = nullptr;
    QHash<QString, QJsonObject> m_balances; // provider id -> last fetchBalance result
    QSet<QString> m_balanceLoading;
    QTimer *m_balanceTimer = nullptr;   // periodic refresh
    QTimer *m_balanceSoon = nullptr;    // debounced refresh after jobs and key changes
    void chooseTake(const QString &scene, const QString &take, bool show = true);
    QJsonObject sceneForCut(const QJsonObject &scene, const QString &cut) const;
    QString pathFromUrl(const QString &url) const;
    ModelLimits limitsFor(const QString &modelKey) const;
    QString resolveModel(const QString &capability, const QString &explicitKey) const;
    QVariantMap bundleToVariant(const PromptBundle &b, const QString &modelKey) const;
    QString submit(const QString &modelKey, const QString &capability, const QString &label,
                   const PromptBundle &bundle, const QJsonObject &params, const QJsonObject &target);
    void onJobFinished(Job *job);
    QString appendHistory(QJsonObject &obj, const QString &srcAbs, const QString &relDir, bool setAsSheet);
    void openedProject();
    double takeDuration(const QString &scene, const QString &take) const;
    QJsonArray materializedClips(const QString &scene) const;
    QString baseTake(const QString &scene, const QString &take) const;
    void showCombination(const QString &scene, const QString &base, QStringList picks);
    void saveClips(const QString &scene, const QJsonArray &clips, const QString &label);

    QString m_configDir;
    QNetworkAccessManager *m_nam;
    SecretStore *m_secrets;
    MediaService *m_media;
    ProviderRegistry *m_registry;
    JobQueue *m_jobs;
    Project *m_project;
    TemplateStore *m_templates;
    ChatSession *m_chat;

    int m_revision = 0;
    int m_providersRevision = 0;
    int m_thumbRevision = 0;
    QString m_lastError;
    QString m_currentScene;
    QSet<QString> m_thumbPending;
    QSet<QString> m_thumbFailed;
    QHash<QString, QPair<QString, QString>> m_mcpToolNames; // chat name -> (provider, tool)

    QPointer<MediaTask> m_exportTask;
    double m_exportProgress = 0;
    QVariantMap m_busyEdits;

    QMediaCaptureSession *m_captureSession = nullptr;
    QMediaRecorder *m_recorder = nullptr;
    QAudioInput *m_audioInput = nullptr;
    bool m_dictating = false;
    QString m_dictationField;
};

} // namespace director
