#include "ServiceWizardDialog.h"

#include <functional>
#include <memory>
#include <array>
#include <filesystem>

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSpinBox>
#include <QTextEdit>
#include <QVBoxLayout>

#include "AppContext.h"
#include "Format.h"
#include "ImagePanel.h"
#include "SlotPickerDialog.h"
#include "UiKit.h"

namespace {

const std::array<const char* const, 6> kPlatformNames = {{ "Spotify", "Apple Music", "Яндекс Музыка", "VK Музыка", "YouTube Music", "Звук" }};
constexpr int kDefaultDeadlineDays = 14;
constexpr int kDefaultReleaseDays = 30;
constexpr int kMaxCommentHeight = 80;

QString audioFilter() {
    return Format::ru("Аудио и архивы (*.wav *.mp3 *.flac *.ogg *.zip)");
}

}  // namespace

ServiceWizardDialog::ServiceWizardDialog(AppContext& context, ThemeManager& themeManager, int serviceId, QWidget* parent)
    : QDialog(parent),
      context_(context),
      themeManager_(themeManager),
      service_(context.catalog().service(serviceId)),
      clientId_(context.currentPersonId()) {
    setWindowTitle(Format::ru("Заказ услуги: %1").arg(Format::qs(service_.getName())));
    setMinimumSize(640, 560);

    auto* outer = new QVBoxLayout(this);
    auto* content = new QWidget(this);
    auto* root = new QVBoxLayout(content);
    root->setContentsMargins(4, 4, 12, 4);
    root->setSpacing(12);
    buildHeader(content);

    auto formOwner = std::make_unique<QFormLayout>();
    form_ = formOwner.get();
    form_->setRowWrapPolicy(QFormLayout::WrapLongRows);
    form_->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form_->setVerticalSpacing(10);
    buildForm(form_);
    root->addLayout(formOwner.release());

    noteLabel_ = ui::label(QString(), "caption", content);
    root->addWidget(noteLabel_);
    root->addStretch(1);
    outer->addWidget(ui::scroll(content, this), 1);

    auto bottomOwner = std::make_unique<QHBoxLayout>();
    auto* bottom = bottomOwner.get();
    priceLabel_ = ui::label(QString(), "price", this);
    bottom->addWidget(priceLabel_, 1);
    auto* buttons = new QDialogButtonBox(this);
    submitBtn_ = buttons->addButton(Format::ru("Добавить в «Мои покупки»"), QDialogButtonBox::AcceptRole);
    submitBtn_->setProperty("variant", QStringLiteral("primary"));
    QPushButton* cancel = buttons->addButton(Format::ru("Отмена"), QDialogButtonBox::RejectRole);
    cancel->setProperty("variant", QStringLiteral("secondary"));
    bottom->addWidget(buttons);
    outer->addLayout(bottomOwner.release());
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(submitBtn_, &QPushButton::clicked, this, &ServiceWizardDialog::onSubmit);

    updateVisibility();
    updatePrice();
}

void ServiceWizardDialog::buildHeader(QWidget* content) {
    auto* root = qobject_cast<QVBoxLayout*>(content->layout());
    auto* image = new ImagePanel(QStringLiteral("services/%1.jpg").arg(Format::qs(service_.getImageKey())), themeManager_, content);
    image->setAspectRatio(16.0 / 9.0);
    image->setMaximumHeight(160);
    root->addWidget(image);
    root->addWidget(ui::label(Format::qs(service_.getName()), "h2", content));
    root->addWidget(ui::label(Format::qs(service_.getFullDescription().empty() ? service_.getShortDescription()
                                                                              : service_.getFullDescription()),
                              "caption", content));
}

void ServiceWizardDialog::buildForm(QFormLayout* form) {
    const WizardTemplate tpl = service_.wizardTemplate();
    if (service_.usesTariffs()) addTariffRow(form);

    if (tpl == WizardTemplate::SLOT) {
        addSlotRows(form);
    }
    else if (tpl == WizardTemplate::PER_TRACK_ORDER) {
        formatCombo_ = new QComboBox(this);
        formatCombo_->addItem(Format::ru("В студии (слот 2 часа на трек)"), false);
        formatCombo_->addItem(Format::ru("Онлайн (загрузка файлов)"), true);
        form->addRow(Format::ru("Формат"), formatCombo_);
        formatRow_ = formatCombo_;
        tracksSpin_ = new QSpinBox(this);
        tracksSpin_->setRange(1, PerTrackService::kMaxTracks);
        form->addRow(Format::ru("Число треков"), tracksSpin_);
        tracksRow_ = tracksSpin_;
        addSlotRows(form);
        trackTitleEdit_ = new QLineEdit(this);
        form->addRow(Format::ru("Название трека *"), trackTitleEdit_);
        trackTitleRow_ = trackTitleEdit_;
        genreEdit_ = new QLineEdit(this);
        form->addRow(Format::ru("Жанр"), genreEdit_);
        genreRow_ = genreEdit_;
    }
    else if (tpl == WizardTemplate::BRIEF) {
        addBriefRows(form);
    }
    else {
        addReleaseRows(form);
    }
    addFileRows(form);

    commentEdit_ = new QTextEdit(this);
    commentEdit_->setMaximumHeight(kMaxCommentHeight);
    commentEdit_->setPlaceholderText(Format::ru("Комментарий (необязательно)"));
    form->addRow(Format::ru("Комментарий"), commentEdit_);
}

void ServiceWizardDialog::addTariffRow(QFormLayout* form) {
    tariffCombo_ = new QComboBox(this);
    for (const Tariff& t : service_.tariffs()) {
        const QString suffix = service_.model() == ServiceModel::PER_TRACK ? Format::ru(" за трек") : QString();
        tariffCombo_->addItem(Format::ru("%1 — %2%3").arg(Format::qs(t.name), Format::money(t.price), suffix), t.id);
        if (!t.note.empty()) tariffCombo_->setItemData(tariffCombo_->count() - 1, Format::qs(t.note), Qt::ToolTipRole);
    }
    form->addRow(Format::ru("Тариф"), tariffCombo_);
    connect(tariffCombo_, &QComboBox::currentIndexChanged, this, [this]() {
        slot_.reset();
        fillEngineers();
        fillRooms();
        onParamsChanged();
    });
}

void ServiceWizardDialog::addSlotRows(QFormLayout* form) {
    roomCombo_ = new QComboBox(this);
    form->addRow(Format::ru("Зал"), roomCombo_);
    roomRow_ = roomCombo_;
    slotRows_.push_back(roomCombo_);

    const auto* hourly = dynamic_cast<const HourlyService*>(&service_);
    if (hourly != nullptr) {
        hoursSpin_ = new QDoubleSpinBox(this);
        hoursSpin_->setRange(Session::kMinHours, Session::kMaxHours);
        hoursSpin_->setSingleStep(0.5);
        hoursSpin_->setDecimals(1);
        hoursSpin_->setValue(2.0);
        hoursSpin_->setSuffix(Format::ru(" ч"));
        form->addRow(Format::ru("Длительность"), hoursSpin_);
        hoursRow_ = hoursSpin_;
    }

    engineerCombo_ = new QComboBox(this);
    form->addRow(Format::ru("Звукорежиссёр"), engineerCombo_);
    engineerRows_.push_back(engineerCombo_);

    if (const bool recording = hourly != nullptr && hourly->mode() == HourlyMode::RECORDING; recording) {
        producerCombo_ = new QComboBox(this);
        producerCombo_->addItem(Format::ru("Без продюсера"), 0);
        for (const Producer& p : context_.studio().producers())
            producerCombo_->addItem(Format::ru("%1 (+%2 в час)").arg(Format::qs(p.getName()), Format::money(p.getHourlyRate())), p.getId());
        form->addRow(Format::ru("Продюсер"), producerCombo_);
        recordingRows_.push_back(producerCombo_);
    }
    if (hourly != nullptr) {
        equipmentList_ = new QListWidget(this);
        equipmentList_->setMaximumHeight(110);
        form->addRow(Format::ru("Аренда оборудования"), equipmentList_);
        slotRows_.push_back(equipmentList_);
        connect(equipmentList_, &QListWidget::itemChanged, this, &ServiceWizardDialog::onParamsChanged);
    }

    auto* slotBox = new QWidget(this);
    auto* slotLayout = new QHBoxLayout(slotBox);
    slotLayout->setContentsMargins(0, 0, 0, 0);
    slotButton_ = ui::iconButton(Format::ru("Выбрать дату и время"), QStringLiteral("calendar"), "secondary", themeManager_, slotBox);
    slotLabel_ = ui::label(Format::ru("Время не выбрано"), "caption", slotBox);
    slotLayout->addWidget(slotButton_);
    slotLayout->addWidget(slotLabel_, 1);
    form->addRow(Format::ru("Время *"), slotBox);
    slotRows_.push_back(slotBox);

    if (hourly != nullptr && hourly->mode() == HourlyMode::RECORDING) {
        trackTitleEdit_ = new QLineEdit(this);
        trackTitleEdit_->setPlaceholderText(Format::ru("По названию будет создан проект"));
        form->addRow(Format::ru("Название трека *"), trackTitleEdit_);
        trackTitleRow_ = trackTitleEdit_;
        genreEdit_ = new QLineEdit(this);
        form->addRow(Format::ru("Жанр"), genreEdit_);
        genreRow_ = genreEdit_;
    }

    fillRooms();
    fillEngineers();
    connect(roomCombo_, &QComboBox::currentIndexChanged, this, &ServiceWizardDialog::onRoomChanged);
    connect(engineerCombo_, &QComboBox::currentIndexChanged, this, [this]() { slot_.reset(); onParamsChanged(); });
    if (hoursSpin_ != nullptr)
        connect(hoursSpin_, &QDoubleSpinBox::valueChanged, this, [this]() { slot_.reset(); onParamsChanged(); });
    if (producerCombo_ != nullptr)
        connect(producerCombo_, &QComboBox::currentIndexChanged, this, &ServiceWizardDialog::onParamsChanged);
    if (tracksSpin_ != nullptr)
        connect(tracksSpin_, &QSpinBox::valueChanged, this, [this]() { slot_.reset(); onParamsChanged(); });
    if (formatCombo_ != nullptr)
        connect(formatCombo_, &QComboBox::currentIndexChanged, this, [this]() { slot_.reset(); updateVisibility(); onParamsChanged(); });
    connect(slotButton_, &QPushButton::clicked, this, &ServiceWizardDialog::onChooseSlot);
    fillEquipment();
}

void ServiceWizardDialog::addBriefRows(QFormLayout* form) {
    // Тариф со слотом («Песня в подарок») добавляет выбор зала, времени, название трека и минус
    addSlotRows(form);
    for (QWidget* w : slotRows_)
        if (w == equipmentList_) w->hide();

    if (trackTitleEdit_ == nullptr) {
        trackTitleEdit_ = new QLineEdit(this);
        form->addRow(Format::ru("Название трека *"), trackTitleEdit_);
        trackTitleRow_ = trackTitleEdit_;
    }
    if (genreEdit_ == nullptr) {
        genreEdit_ = new QLineEdit(this);
        form->addRow(Format::ru("Жанр *"), genreEdit_);
        genreRow_ = genreEdit_;
    }
    moodEdit_ = new QLineEdit(this);
    form->addRow(Format::ru("Настроение"), moodEdit_);
    referencesEdit_ = new QTextEdit(this);
    referencesEdit_->setMaximumHeight(kMaxCommentHeight);
    referencesEdit_->setPlaceholderText(Format::ru("Ссылки и названия треков-референсов"));
    form->addRow(Format::ru("Референсы"), referencesEdit_);
    deadlineEdit_ = new QDateEdit(QDate::currentDate().addDays(kDefaultDeadlineDays), this);
    deadlineEdit_->setCalendarPopup(true);
    deadlineEdit_->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    deadlineEdit_->setMinimumDate(QDate::currentDate());
    form->addRow(Format::ru("Желаемый срок"), deadlineEdit_);
}

void ServiceWizardDialog::addReleaseRows(QFormLayout* form) {
    releaseTitleEdit_ = new QLineEdit(this);
    form->addRow(Format::ru("Название релиза *"), releaseTitleEdit_);
    artistEdit_ = new QLineEdit(this);
    form->addRow(Format::ru("Исполнитель *"), artistEdit_);
    auto* platforms = new QWidget(this);
    auto* pl = new QVBoxLayout(platforms);
    pl->setContentsMargins(0, 0, 0, 0);
    for (const char* name : kPlatformNames) {
        auto* box = new QCheckBox(Format::ru(name), platforms);
        box->setChecked(true);
        platformChecks_.push_back(box);
        pl->addWidget(box);
    }
    form->addRow(Format::ru("Площадки"), platforms);
    releaseDateEdit_ = new QDateEdit(QDate::currentDate().addDays(kDefaultReleaseDays), this);
    releaseDateEdit_->setCalendarPopup(true);
    releaseDateEdit_->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    releaseDateEdit_->setMinimumDate(QDate::currentDate());
    form->addRow(Format::ru("Желаемая дата выхода"), releaseDateEdit_);
}

void ServiceWizardDialog::addFileRows(QFormLayout* form) {
    const WizardTemplate tpl = service_.wizardTemplate();
    if (const bool wantsAudio = tpl == WizardTemplate::PER_TRACK_ORDER || tpl == WizardTemplate::RELEASE || tpl == WizardTemplate::BRIEF;
        wantsAudio) {
        auto* box = new QWidget(this);
        auto* layout = new QVBoxLayout(box);
        layout->setContentsMargins(0, 0, 0, 0);
        audioList_ = new QListWidget(box);
        audioList_->setMaximumHeight(110);
        layout->addWidget(audioList_);
        audioButtons_ = new QWidget(box);
        auto* bl = new QHBoxLayout(audioButtons_);
        bl->setContentsMargins(0, 0, 0, 0);
        auto* add = ui::iconButton(Format::ru("Добавить файлы"), QStringLiteral("upload"), "secondary", themeManager_, audioButtons_);
        auto* remove = ui::iconButton(Format::ru("Убрать"), QStringLiteral("trash"), "ghost", themeManager_, audioButtons_);
        bl->addWidget(add);
        bl->addWidget(remove);
        bl->addStretch(1);
        layout->addWidget(audioButtons_);
        form->addRow(Format::ru("Аудиофайлы"), box);
        audioRows_.push_back(box);
        connect(add, &QPushButton::clicked, this, &ServiceWizardDialog::onAddAudio);
        connect(remove, &QPushButton::clicked, this, &ServiceWizardDialog::onRemoveAudio);
    }
    if (tpl == WizardTemplate::BRIEF) {
        referenceRow_ = new QWidget(this);
        auto* rl = new QHBoxLayout(referenceRow_);
        rl->setContentsMargins(0, 0, 0, 0);
        auto* pick = ui::iconButton(Format::ru("Выбрать файл"), QStringLiteral("file"), "secondary", themeManager_, referenceRow_);
        referenceLabel_ = ui::label(Format::ru("Файл не выбран (необязательно)"), "caption", referenceRow_);
        rl->addWidget(pick);
        rl->addWidget(referenceLabel_, 1);
        form->addRow(Format::ru("Файл-референс"), referenceRow_);
        connect(pick, &QPushButton::clicked, this, &ServiceWizardDialog::onChooseReference);
    }
    if (tpl == WizardTemplate::RELEASE) {
        coverRow_ = new QWidget(this);
        auto* cl = new QHBoxLayout(coverRow_);
        cl->setContentsMargins(0, 0, 0, 0);
        auto* pick = ui::iconButton(Format::ru("Выбрать обложку"), QStringLiteral("file"), "secondary", themeManager_, coverRow_);
        coverLabel_ = ui::label(Format::ru("png или jpg"), "caption", coverRow_);
        cl->addWidget(pick);
        cl->addWidget(coverLabel_, 1);
        form->addRow(Format::ru("Обложка"), coverRow_);
        connect(pick, &QPushButton::clicked, this, &ServiceWizardDialog::onChooseCover);
    }
}

const Tariff* ServiceWizardDialog::currentTariff() const {
    if (tariffCombo_ == nullptr || tariffCombo_->currentIndex() < 0) return nullptr;
    return &service_.tariff(tariffCombo_->currentData().toInt());
}

std::optional<SessionType> ServiceWizardDialog::slotType() const {
    try {
        return service_.slotType(currentParams());
    }
    catch (const StudioException&) {
        return std::nullopt;
    }
}

bool ServiceWizardDialog::needsSlot() const {
    switch (service_.wizardTemplate()) {
        using enum WizardTemplate;
    case SLOT:
        return true;
    case PER_TRACK_ORDER:
        return formatCombo_ != nullptr && !formatCombo_->currentData().toBool();
    case BRIEF: {
        const Tariff* t = currentTariff();
        return t != nullptr && t->slotHours > 0.0;
    }
    case RELEASE:
        return false;
    }
    return false;
}

ServiceParams ServiceWizardDialog::currentParams() const {
    ServiceParams p;
    if (tariffCombo_ != nullptr && tariffCombo_->currentIndex() >= 0) p.tariffId = tariffCombo_->currentData().toInt();
    if (tracksSpin_ != nullptr) p.tracksCount = tracksSpin_->value();
    if (formatCombo_ != nullptr) p.online = formatCombo_->currentData().toBool();
    if (hoursSpin_ != nullptr) p.hours = hoursSpin_->value();
    if (producerCombo_ != nullptr) p.producerId = producerCombo_->currentData().toInt();

    const Tariff* t = currentTariff();
    const bool slotted = service_.wizardTemplate() == WizardTemplate::SLOT ||
                         (service_.wizardTemplate() == WizardTemplate::PER_TRACK_ORDER && !p.online) ||
                         (t != nullptr && t->slotHours > 0.0);
    if (slotted && roomCombo_ != nullptr && roomCombo_->currentIndex() >= 0) p.roomId = roomCombo_->currentData().toInt();
    if (t != nullptr && t->slotHours > 0.0 && t->slotRoomId != 0) p.roomId = t->slotRoomId;
    if (slotted && equipmentList_ != nullptr) {
        for (int i = 0; i < equipmentList_->count(); ++i)
            if (equipmentList_->item(i)->checkState() == Qt::Checked)
                p.rentedEquipmentIds.push_back(equipmentList_->item(i)->data(Qt::UserRole).toInt());
    }
    return p;
}

void ServiceWizardDialog::fillRooms() {
    if (roomCombo_ == nullptr) return;
    const Tariff* t = currentTariff();
    const bool fixed = t != nullptr && t->slotHours > 0.0 && t->slotRoomId != 0;
    const auto* hourly = dynamic_cast<const HourlyService*>(&service_);
    roomCombo_->blockSignals(true);
    roomCombo_->clear();
    for (const StudioRoom& r : context_.studio().rooms()) {
        if (fixed && r.getId() != t->slotRoomId) continue;
        if (!context_.studio().roomIsUsable(r.getId())) continue;
        QString text = Format::qs(r.getName());
        if (hourly != nullptr) {
            const double rate = hourly->mode() == HourlyMode::RECORDING ? r.getRecordingRatePerHour() : r.getRentalRatePerHour();
            text += Format::ru(" — %1 в час").arg(Format::money(rate));
        }
        roomCombo_->addItem(text, r.getId());
    }
    roomCombo_->blockSignals(false);
    fillEquipment();
}

void ServiceWizardDialog::fillEngineers() {
    if (engineerCombo_ == nullptr) return;
    engineerCombo_->blockSignals(true);
    engineerCombo_->clear();
    const std::optional<SessionType> type = slotType();
    std::optional<Skill> skill;
    if (type.has_value()) skill = requiredSkill(*type);
    engineerCombo_->addItem(Format::ru("Любой (умный подбор)"), 0);
    for (const SoundEngineer& e : context_.studio().engineers()) {
        if (skill.has_value() && !e.hasSkill(*skill)) continue;
        engineerCombo_->addItem(Format::qs(e.getName()), e.getId());
    }
    engineerCombo_->blockSignals(false);
}

void ServiceWizardDialog::fillEquipment() {
    if (equipmentList_ == nullptr || roomCombo_ == nullptr) return;
    equipmentList_->blockSignals(true);
    equipmentList_->clear();
    if (roomCombo_->currentIndex() >= 0) {
        const StudioRoom& room = context_.studio().rooms().get(roomCombo_->currentData().toInt());
        for (int eqId : room.equipmentIds()) {
            const Equipment& eq = context_.studio().equipment().get(eqId);
            if (!eq.isWorking() || eq.getRentalFee() <= 0.0) continue;
            auto* item = new QListWidgetItem(Format::ru("%1 (+%2)").arg(Format::qs(eq.getModel()), Format::money(eq.getRentalFee())), equipmentList_);
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(Qt::Unchecked);
            item->setData(Qt::UserRole, eqId);
        }
    }
    equipmentList_->blockSignals(false);
}

void ServiceWizardDialog::updateVisibility() {
    using enum WizardTemplate;
    const bool slot = needsSlot();
    const std::optional<SessionType> type = slotType();
    const bool engineer = slot && type.has_value() && *type != SessionType::RENTAL;
    const Tariff* t = currentTariff();
    const bool roomFixed = t != nullptr && t->slotHours > 0.0 && t->slotRoomId != 0;
    const bool online = formatCombo_ != nullptr && formatCombo_->currentData().toBool();

    for (QWidget* w : slotRows_) {
        const bool isEquip = w == equipmentList_;
        const bool visible = slot && !(isEquip && service_.wizardTemplate() != SLOT);
        form_->setRowVisible(w, visible && !(w == roomCombo_ && roomFixed));
    }
    for (QWidget* w : engineerRows_) form_->setRowVisible(w, engineer);
    for (QWidget* w : recordingRows_) form_->setRowVisible(w, slot);
    if (trackTitleRow_ != nullptr) {
        const bool titled = service_.wizardTemplate() == PER_TRACK_ORDER ? true : slot;
        form_->setRowVisible(trackTitleRow_, titled);
    }
    if (genreRow_ != nullptr) {
        const bool genre = service_.wizardTemplate() == BRIEF || slot;
        form_->setRowVisible(genreRow_, genre);
    }
    const WizardTemplate tpl = service_.wizardTemplate();
    for (QWidget* w : audioRows_) {
        const bool visible = tpl == RELEASE || online || (tpl == BRIEF && slot);
        form_->setRowVisible(w, visible);
    }
    if (tpl == BRIEF) {
        for (QWidget* w : { static_cast<QWidget*>(moodEdit_), static_cast<QWidget*>(referencesEdit_), static_cast<QWidget*>(deadlineEdit_), referenceRow_ })
            if (w != nullptr) form_->setRowVisible(w, !slot);
    }
    noteLabel_->setText(slot ? Format::ru("Время бронируется в момент оплаты: до этого слот остаётся свободным для других.")
                             : Format::ru("Позиция попадёт в очередь заказов после оплаты."));
}

void ServiceWizardDialog::updatePrice() {
    try {
        const double price = context_.catalog().quotePrice(service_.getId(), currentParams(), clientId_);
        priceLabel_->setText(Format::money(price));
    }
    catch (const StudioException&) {
        priceLabel_->setText(Format::ru("—"));
    }
}

void ServiceWizardDialog::onParamsChanged() {
    if (slotLabel_ != nullptr) {
        slotLabel_->setText(slot_.has_value() ? Format::dateTime(*slot_) : Format::ru("Время не выбрано"));
    }
    updateVisibility();
    updatePrice();
}

void ServiceWizardDialog::onRoomChanged() {
    slot_.reset();
    fillEquipment();
    onParamsChanged();
}

void ServiceWizardDialog::onChooseSlot() {
    const ServiceParams params = currentParams();
    const std::optional<SessionType> type = slotType();
    if (!type.has_value() || params.roomId == 0) {
        ui::error(this, Format::ru("Сначала выберите зал"));
        return;
    }
    SlotQuery q;
    q.roomId = params.roomId;
    const Tariff* t = currentTariff();
    q.roomFixed = t != nullptr && t->slotHours > 0.0 && t->slotRoomId != 0;
    q.needsEngineer = *type != SessionType::RENTAL;
    q.engineerId = engineerCombo_ != nullptr ? engineerCombo_->currentData().toInt() : 0;
    q.skill = requiredSkill(*type);
    q.hours = service_.slotHours(params);
    q.clientId = clientId_;
    SlotPickerDialog dlg(context_, themeManager_, q, this);
    if (dlg.exec() != QDialog::Accepted || !dlg.choice().has_value()) return;

    const SlotChoice choice = *dlg.choice();
    if (roomCombo_ != nullptr && choice.roomId != params.roomId) {
        const int idx = roomCombo_->findData(choice.roomId);
        if (idx >= 0) {
            roomCombo_->blockSignals(true);
            roomCombo_->setCurrentIndex(idx);
            roomCombo_->blockSignals(false);
            fillEquipment();
        }
    }
    slot_ = choice.start;
    onParamsChanged();
}

void ServiceWizardDialog::onAddAudio() {
    const QStringList files = QFileDialog::getOpenFileNames(this, Format::ru("Выберите файлы"), QString(), audioFilter());
    for (const QString& f : files) {
        bool exists = false;
        for (int i = 0; i < audioList_->count(); ++i)
            if (audioList_->item(i)->data(Qt::UserRole).toString() == f) exists = true;
        if (exists) continue;
        auto* item = new QListWidgetItem(QFileInfo(f).fileName(), audioList_);
        item->setData(Qt::UserRole, f);
        item->setToolTip(f);
    }
}

void ServiceWizardDialog::onRemoveAudio() const {
    qDeleteAll(audioList_->selectedItems());
}

void ServiceWizardDialog::onChooseReference() {
    const QString f = QFileDialog::getOpenFileName(this, Format::ru("Файл-референс"), QString(), audioFilter());
    if (f.isEmpty()) return;
    referencePath_ = f;
    referenceLabel_->setText(QFileInfo(f).fileName());
}

void ServiceWizardDialog::onChooseCover() {
    const QString f = QFileDialog::getOpenFileName(this, Format::ru("Обложка"), QString(), Format::ru("Изображения (*.png *.jpg *.jpeg)"));
    if (f.isEmpty()) return;
    coverPath_ = f;
    coverLabel_->setText(QFileInfo(f).fileName());
}

QStringList ServiceWizardDialog::selectedPlatforms() const {
    QStringList names;
    for (const QCheckBox* box : platformChecks_)
        if (box->isChecked()) names << box->text();
    return names;
}

std::map<std::string, std::string, std::less<>> ServiceWizardDialog::buildDetails() const {
    std::map<std::string, std::string, std::less<>> d;
    const auto put = [&d](const char* key, const QString& value) {
        if (!value.trimmed().isEmpty()) d[key] = Format::std8(value.trimmed());
    };
    if (trackTitleEdit_ != nullptr) put(DetailKey::kTrackTitle, trackTitleEdit_->text());
    if (genreEdit_ != nullptr) put(DetailKey::kGenre, genreEdit_->text());
    if (moodEdit_ != nullptr) put(DetailKey::kMood, moodEdit_->text());
    if (referencesEdit_ != nullptr) put(DetailKey::kReferences, referencesEdit_->toPlainText());
    if (deadlineEdit_ != nullptr && !needsSlot()) put(DetailKey::kDeadline, deadlineEdit_->date().toString(QStringLiteral("dd.MM.yyyy")));
    if (releaseTitleEdit_ != nullptr) put(DetailKey::kReleaseTitle, releaseTitleEdit_->text());
    if (artistEdit_ != nullptr) put(DetailKey::kArtist, artistEdit_->text());
    if (!platformChecks_.empty()) put(DetailKey::kPlatforms, selectedPlatforms().join(QStringLiteral(", ")));
    if (releaseDateEdit_ != nullptr) put(DetailKey::kReleaseDate, releaseDateEdit_->date().toString(QStringLiteral("dd.MM.yyyy")));
    put(DetailKey::kComment, commentEdit_->toPlainText());
    return d;
}

std::vector<OrderFile> ServiceWizardDialog::buildFiles() const {
    std::vector<OrderFile> files;
    const auto add = [&files](const char* role, const QString& path) {
        OrderFile f;
        f.role = role;
        f.path = Format::std8(path);
        files.push_back(f);
    };
    const bool online = formatCombo_ != nullptr && formatCombo_->currentData().toBool();
    const WizardTemplate tpl = service_.wizardTemplate();
    if (const bool audioShown = tpl == WizardTemplate::RELEASE || online || (tpl == WizardTemplate::BRIEF && needsSlot());
        audioList_ != nullptr && audioShown) {
        for (int i = 0; i < audioList_->count(); ++i) add(FileRole::kAudio, audioList_->item(i)->data(Qt::UserRole).toString());
    }
    if (!referencePath_.isEmpty() && !needsSlot()) add(FileRole::kReference, referencePath_);
    if (!coverPath_.isEmpty()) add(FileRole::kCover, coverPath_);
    return files;
}

NewOrderItem ServiceWizardDialog::buildItem() const {
    NewOrderItem item;
    item.serviceId = service_.getId();
    item.params = currentParams();
    if (needsSlot()) item.slotStart = slot_;
    if (engineerCombo_ != nullptr && needsSlot()) item.requestedEngineerId = engineerCombo_->currentData().toInt();
    item.details = buildDetails();
    item.files = buildFiles();
    return item;
}

void ServiceWizardDialog::onSubmit() {
    if (needsSlot() && !slot_.has_value()) {
        ui::error(this, Format::ru("Выберите дату и время"));
        return;
    }
    const NewOrderItem item = buildItem();
    const bool ok = ui::guarded(this, [this, &item]() { context_.checkout().addItem(item, context_.now()); });
    if (ok) accept();
}
