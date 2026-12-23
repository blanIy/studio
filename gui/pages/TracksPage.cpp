#include "TracksPage.h"

#include <filesystem>

#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QTableWidget>
#include <QVBoxLayout>
#ifdef STUDIO_HAS_MULTIMEDIA
#include <QAudioOutput>
#include <QMediaPlayer>
#include <QUrl>
#endif

#include "AppContext.h"
#include "FormDialog.h"
#include "Format.h"
#include "PageHeader.h"
#include "UiKit.h"

TracksPage::TracksPage(AppContext& context, ThemeManager& themeManager, QWidget* parent)
    : PageBase(parent), context_(context), themeManager_(themeManager) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(12);
    root->addWidget(new PageHeader(Format::ru("Треки"), Format::ru("Версии материала по проектам: демо, сведение, мастер"), nullptr, this));

    bar_ = new QWidget(this);
    auto* bar = new QHBoxLayout(bar_);
    bar->setContentsMargins(0, 0, 0, 0);
    playBtn_ = ui::iconButton(Format::ru("Слушать"), QStringLiteral("play"), "secondary", themeManager_, bar_);
    uploadBtn_ = ui::iconButton(Format::ru("Загрузить версию"), QStringLiteral("upload"), "primary", themeManager_, bar_);
    deleteBtn_ = ui::iconButton(Format::ru("Удалить"), QStringLiteral("trash"), "danger", themeManager_, bar_);
    slider_ = new QSlider(Qt::Horizontal, bar_);
    nowPlaying_ = ui::label(QString(), "caption", bar_);
    bar->addWidget(playBtn_);
    bar->addWidget(slider_, 1);
    bar->addWidget(nowPlaying_);
    bar->addWidget(uploadBtn_);
    bar->addWidget(deleteBtn_);
    root->addWidget(bar_);

    table_ = ui::table({ Format::ru("Трек"), Format::ru("Проект"), Format::ru("Версия"), Format::ru("Длительность"), Format::ru("Добавлен"), Format::ru("Примечание") }, this);
    root->addWidget(table_, 1);

    connect(uploadBtn_, &QPushButton::clicked, this, &TracksPage::upload);
    connect(deleteBtn_, &QPushButton::clicked, this, &TracksPage::removeTrack);
    connect(playBtn_, &QPushButton::clicked, this, &TracksPage::togglePlay);
#ifdef STUDIO_HAS_MULTIMEDIA
    player_ = new QMediaPlayer(this);
    output_ = new QAudioOutput(this);
    player_->setAudioOutput(output_);
    connect(player_, &QMediaPlayer::durationChanged, slider_, [this](qint64 d) { slider_->setRange(0, static_cast<int>(d)); });
    connect(player_, &QMediaPlayer::positionChanged, slider_, [this](qint64 p) { if (!slider_->isSliderDown()) slider_->setValue(static_cast<int>(p)); });
    connect(slider_, &QSlider::sliderMoved, player_, [this](int v) { player_->setPosition(v); });
    connect(player_, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState s) {
        playBtn_->setText(s == QMediaPlayer::PlayingState ? Format::ru("Пауза") : Format::ru("Слушать"));
    });
#else
    playBtn_->setVisible(false);
    slider_->setVisible(false);
    nowPlaying_->setVisible(false);
#endif
}

TracksPage::~TracksPage() = default;

void TracksPage::refresh() {
    if (!context_.loggedIn()) return;
    const Role role = context_.currentRole();
    uploadBtn_->setVisible(role != Role::CLIENT);
    deleteBtn_->setVisible(role == Role::ADMIN);
    const auto tracks = context_.tracks().visibleTracks();
    table_->setRowCount(static_cast<int>(tracks.size()));
    int row = 0;
    for (const Track* t : tracks) {
        ui::setCell(table_, row, 0, Format::qs(t->getTitle()), t->getId());
        ui::setCell(table_, row, 1, Format::projectTitle(context_.studio(), t->getProjectId()));
        ui::setCell(table_, row, 2, Format::qs(versionLabel(t->getVersion())));
        ui::setCell(table_, row, 3, t->getDurationSeconds() > 0 ? Format::qs(t->formatDuration()) : QStringLiteral("—"));
        ui::setCell(table_, row, 4, Format::dateTime(t->getAddedAt()));
        ui::setCell(table_, row, 5, Format::qs(t->getNote()));
        ++row;
    }
}

int TracksPage::selectedId() const {
    const auto items = table_->selectedItems();
    return items.isEmpty() ? 0 : table_->item(items.first()->row(), 0)->data(Qt::UserRole).toInt();
}

void TracksPage::upload() {
    using enum TrackVersion;
    std::vector<std::pair<QString, QVariant>> projects;
    std::vector<const Project*> list;
    if (context_.currentRole() == Role::ENGINEER) list = context_.studio().queries().projectsOfEngineer(context_.currentPersonId());
    else
        for (const Project& p : context_.studio().queries().projects()) list.push_back(&p);
    for (const Project* p : list) projects.emplace_back(Format::ru("%1 — %2").arg(Format::qs(p->getTitle()), Format::clientName(context_.studio(), p->getClientId())), p->getId());
    if (projects.empty()) return ui::info(this, Format::ru("Загрузка"), Format::ru("Нет доступных проектов."));

    FormDialog dlg(Format::ru("Загрузка трека"), this);
    const auto* project = dlg.addCombo(Format::ru("Проект"), projects);
    auto* title = dlg.addText(Format::ru("Название"));
    const auto* version = dlg.addCombo(Format::ru("Версия"), { { Format::qs(versionLabel(DEMO)), static_cast<int>(DEMO) },
                                                          { Format::qs(versionLabel(MIX)), static_cast<int>(MIX) },
                                                          { Format::qs(versionLabel(MASTER)), static_cast<int>(MASTER) } });
    const auto* note = dlg.addText(Format::ru("Примечание"));
    auto* fileEdit = dlg.addText(Format::ru("Файл"), QString(), Format::ru("wav, mp3, flac или ogg"));
    fileEdit->setReadOnly(true);
    auto* pick = ui::button(Format::ru("Выбрать файл…"), "secondary", &dlg);
    dlg.addWidget(QString(), pick);
    connect(pick, &QPushButton::clicked, &dlg, [&dlg, &fileEdit, &title]() {
        const QString f = QFileDialog::getOpenFileName(&dlg, Format::ru("Аудиофайл"), QString(), Format::ru("Аудио (*.wav *.mp3 *.flac *.ogg)"));
        if (!f.isEmpty()) {
            fileEdit->setText(f);
            if (title->text().isEmpty()) title->setText(QFileInfo(f).completeBaseName());
        }
    });
    dlg.setApplier([this, &fileEdit, &project, &title, &version, &note]() {
        context_.tracks().importTrack(std::filesystem::path(fileEdit->text().toStdWString()), project->currentData().toInt(), Format::std8(title->text()),
                                      static_cast<TrackVersion>(version->currentData().toInt()), Format::std8(note->text()), context_.now());
    });
    if (dlg.exec() == QDialog::Accepted) emit dataChanged();
}

void TracksPage::removeTrack() {
    const int id = selectedId();
    if (id == 0) return;
    if (!ui::confirm(this, Format::ru("Удаление"), Format::ru("Удалить выбранную версию трека вместе с файлом?"))) return;
    if (ui::guarded(this, [this, &id]() { context_.tracks().deleteTrack(id); })) emit dataChanged();
}

void TracksPage::togglePlay() const {
#ifdef STUDIO_HAS_MULTIMEDIA
    auto* const messageParent = qobject_cast<QWidget*>(player_->parent());
    if (player_->playbackState() == QMediaPlayer::PlayingState) {
        player_->pause();
        return;
    }
    const int id = selectedId();
    if (id == 0) return ui::info(messageParent, Format::ru("Треки"), Format::ru("Выберите трек в таблице."));
    ui::guarded(messageParent, [this, id]() {
        const auto path = context_.tracks().audioFilePath(id);
        player_->setSource(QUrl::fromLocalFile(QString::fromStdWString(path.wstring())));
        nowPlaying_->setText(Format::qs(context_.studio().queries().tracks().get(id).getTitle()));
        player_->play();
    });
#endif
}
