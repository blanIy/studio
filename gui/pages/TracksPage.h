#pragma once
#include "PageBase.h"

class QLabel;
class QPushButton;
class QSlider;
class QTableWidget;
class AppContext;
class ThemeManager;
#ifdef STUDIO_HAS_MULTIMEDIA
class QAudioOutput;
class QMediaPlayer;
#endif

// Треки: клиент слушает свои, звукорежиссёр загружает версии (демо, сведение, мастер), администратор управляет всем.
class TracksPage : public PageBase {
    Q_OBJECT
public:
    TracksPage(AppContext& context, ThemeManager& themeManager, QWidget* parent = nullptr);
    ~TracksPage() override;
    void refresh() override;

private:
    int selectedId() const;
    void upload();
    void removeTrack();
    void togglePlay() const;

    AppContext& context_;
    ThemeManager& themeManager_;
    QTableWidget* table_ = nullptr;
    QWidget* bar_ = nullptr;
    QPushButton* uploadBtn_ = nullptr;
    QPushButton* deleteBtn_ = nullptr;
    QPushButton* playBtn_ = nullptr;
    QSlider* slider_ = nullptr;
    QLabel* nowPlaying_ = nullptr;
#ifdef STUDIO_HAS_MULTIMEDIA
    QMediaPlayer* player_ = nullptr;
    QAudioOutput* output_ = nullptr;
#endif
};
