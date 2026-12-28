#pragma once
#include "macro.h"
#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(int selected READ selected NOTIFY changed)
    Q_PROPERTY(QVariantList actions READ actions NOTIFY changed)
    Q_PROPERTY(QVariantList bank READ bank NOTIFY changed)
    Q_PROPERTY(QStringList keys READ keys CONSTANT)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString changes READ changes NOTIFY changed)
    Q_PROPERTY(int used READ used NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool online READ online NOTIFY changed)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(bool canPaste READ canPaste NOTIFY changed)
    Q_PROPERTY(bool canRestore READ canRestore NOTIFY changed)
    Q_PROPERTY(bool incomplete READ incomplete NOTIFY changed)
  public:
    using Open = std::function<Via::Exchange()>;
    explicit Backend(QObject *parent = nullptr, Open open = Via::openDevice);
    Q_PROPERTY(bool live READ live WRITE setLive NOTIFY changed)
    Q_PROPERTY(bool previewPending READ previewPending NOTIFY previewStateChanged)
    bool live() const { return liveEnabled; }
    bool previewPending() const { return sending || shown != original.lighting(); }
    void setLive(bool on);
    Q_INVOKABLE void finishPreview();
    Q_INVOKABLE void dragLight(int field, int value);
    Q_INVOKABLE void endDrag();
    Q_PROPERTY(bool onboard READ onboard NOTIFY changed)
    Q_PROPERTY(QVariantList presets READ presets NOTIFY changed)
    Q_PROPERTY(QStringList library READ library NOTIFY libraryChanged)
    bool onboard() const { return connected && !current.presets.isEmpty(); }
    QVariantList presets() const;
    QStringList library() const { return titles; }
    Q_INVOKABLE void capture(int slot, QString title, bool favorite);
    Q_INVOKABLE void favorite(int slot);
    Q_INVOKABLE void clearPreset(int slot);
    Q_INVOKABLE void loadPreset(int slot);
    Q_INVOKABLE void saveLocal(QString title, int replace = -1);
    Q_INVOKABLE void loadLocal(int row);
    Q_INVOKABLE void refreshLibrary();
    Q_INVOKABLE void openLibrary();
    Q_PROPERTY(QVariantList layout READ layout CONSTANT)
    Q_PROPERTY(QVariantList bindings READ bindings NOTIFY changed)
    Q_PROPERTY(QVariantList catalog READ catalog CONSTANT)
    Q_PROPERTY(QStringList effects READ effects CONSTANT)
    Q_PROPERTY(QVariantList side READ side NOTIFY changed)
    Q_PROPERTY(QStringList sideKeys READ sideKeys NOTIFY changed)
    QVariantList side() const;
    QStringList sideKeys() const;
    Q_INVOKABLE void sideSetting(int field, int value);
    Q_INVOKABLE void dragSide(int field, int value);
    Q_PROPERTY(QVariantList rgb READ rgb NOTIFY changed)
    Q_PROPERTY(int layer READ layer WRITE setLayer NOTIFY changed)
    Q_PROPERTY(int battery READ battery NOTIFY changed)
    Q_PROPERTY(bool syncEnabled READ syncEnabled NOTIFY changed)
    Q_PROPERTY(bool hasService READ hasService CONSTANT)
    QVariantList layout() const { return positions; }
    QVariantList catalog() const { return entries; }
    QVariantList bindings() const;
    QStringList effects() const { return modes; }
    QVariantList rgb() const;
    int layer() const { return level; }
    void setLayer(int n);
    int battery() const { return original.battery; }
    bool syncEnabled() const;
    bool hasService() const;
    Q_INVOKABLE void setSync(bool on);
    Q_INVOKABLE void bind(int pos, int code);
    Q_INVOKABLE void light(int field, int value);
    Q_INVOKABLE void color(int hue, int sat);
    int selected() const { return index; }
    QStringList keys() const { return Macro::keys(); }
    int used() const { return broken ? 0 : Macro::used(current); }
    bool busy() const { return working; }
    bool online() const { return connected; }
    bool incomplete() const { return broken; }
    bool dirty() const { return !(current == original); }
    bool canUndo() const { return !undoStack.isEmpty(); }
    bool canRedo() const { return !redoStack.isEmpty(); }
    bool canPaste() const { return !copied.isEmpty(); }
    bool canRestore() const;
    QString status() const { return message; }
    QString changes() const;
    QVariantList actions() const;
    QVariantList bank() const;
    Q_INVOKABLE void selectSlot(int id);
    Q_INVOKABLE bool edit(int row, int kind, QString value, int key, int mods);
    Q_INVOKABLE void move(int row, int delta);
    Q_INVOKABLE void example();
    Q_INVOKABLE void copySlot();
    Q_INVOKABLE void pasteSlot();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void transfer(bool save);
    Q_INVOKABLE void restore();
    Q_INVOKABLE void refreshBattery();

  signals:
    void changed();
    void libraryChanged();
    void readyToClose();
    void previewStateChanged();

  private:
    QStringList titles, paths;
    QList<Via::Lighting> localLights;
    void useLighting(Via::Lighting light);
    void putRecord(int slot, const QByteArray &r);
    Open openDevice;
    QTimer previewTimer;
    QElapsedTimer lastPreview;
    Via::Lighting shown{};
    bool liveEnabled = true, sending = false, paused = false, dragging = false;
    std::function<void()> pending;
    void queuePreview();
    void sendPreview();
    Via::Lighting desiredLight() const;
    bool defer(std::function<void()> action);
    void push(const Via::Image &next);
    bool setSlot(const QByteArray &v);
    QString label(int code) const;
    QVariantList positions, entries;
    QStringList modes;
    QHash<int, QString> names;
    int level = 2;
    int index = 0;
    bool working = false, connected = false, broken = false;
    Via::Image original, current;
    QList<Via::Image> undoStack, redoStack;
    QByteArray copied;
    QString message;
};
