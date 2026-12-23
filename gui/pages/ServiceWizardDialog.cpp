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
    pricing_.form_ = formOwner.get();
    pricing_.form_->setRowWrapPolicy(QFormLayout::WrapLongRows);
    pricing_.form_->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    pricing_.form_->setVerticalSpacing(10);
    buildForm(pricing_.form_);
    root->addLayout(formOwner.release());

    pricing_.noteLabel_ = ui::label(QString(), "caption", content);
    root->addWidget(pricing_.noteLabel_);
    root->addStretch(1);
    outer->addWidget(ui::scroll(content, this), 1);

    auto bottomOwner = std::make_unique<QHBoxLayout>();
    auto* bottom = bottomOwner.get();
    pricing_.priceLabel_ = ui::label(QString(), "price", this);
    bottom->addWidget(pricing_.priceLabel_, 1);
    auto* buttons = new QDialogButtonBox(this);
    pricing_.submitBtn_ = buttons->addButton(Format::ru("Добавить в «Мои покупки»"), QDialogButtonBox::AcceptRole);
    pricing_.submitBtn_->setProperty("variant", QStringLiteral("primary"));
    QPushButton* cancel = buttons->addButton(Format::ru("Отмена"), QDialogButtonBox::RejectRole);
    cancel->setProperty("variant", QStringLiteral("secondary"));
    bottom->addWidget(buttons);
    outer->addLayout(bottomOwner.release());
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(pricing_.submitBtn_, &QPushButton::clicked, this, &ServiceWizardDialog::onSubmit);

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
        pricing_.formatCombo_ = new QComboBox(this);
        pricing_.formatCombo_->addItem(Format::ru("В студии (слот 2 часа на трек)"), false);
        pricing_.formatCombo_->addItem(Format::ru("Онлайн (загрузка файлов)"), true);
        form->addRow(Format::ru("Формат"), pricing_.formatCombo_);
        pricing_.formatRow_ = pricing_.formatCombo_;
        pricing_.tracksSpin_ = new QSpinBox(this);
        pricing_.tracksSpin_->setRange(1, PerTrackService::kMaxTracks);
        form->addRow(Format::ru("Число треков"), pricing_.tracksSpin_);
        pricing_.tracksRow_ = pricing_.tracksSpin_;
        addSlotRows(form);
        brief_.trackTitleEdit_ = new QLineEdit(this);
        form->addRow(Format::ru("Название трека *"), brief_.trackTitleEdit_);
        brief_.trackTitleRow_ = brief_.trackTitleEdit_;
        brief_.genreEdit_ = new QLineEdit(this);
        form->addRow(Format::ru("Жанр"), brief_.genreEdit_);
        brief_.genreRow_ = brief_.genreEdit_;
    }
    else if (tpl == WizardTemplate::BRIEF) {
        addBriefRows(form);
    }
    else {
        addReleaseRows(form);
    }
    addFileRows(form);

    brief_.commentEdit_ = new QTextEdit(this);
    brief_.commentEdit_->setMaximumHeight(kMaxCommentHeight);
    brief_.commentEdit_->setPlaceholderText(Format::ru("Комментарий (необязательно)"));
    form->addRow(Format::ru("Комментарий"), brief_.commentEdit_);
}

void ServiceWizardDialog::addTariffRow(QFormLayout* form) {
    pricing_.tariffCombo_ = new QComboBox(this);
    for (const Tariff& t : service_.tariffs()) {
        const QString suffix = service_.model() == ServiceModel::PER_TRACK ? Format::ru(" за трек") : QString();
        pricing_.tariffCombo_->addItem(Format::ru("%1 — %2%3").arg(Format::qs(t.name), Format::money(t.price), suffix), t.id);
        if (!t.note.empty()) pricing_.tariffCombo_->setItemData(pricing_.tariffCombo_->count() - 1, Format::qs(t.note), Qt::ToolTipRole);
    }
    form->addRow(Format::ru("Тариф"), pricing_.tariffCombo_);
    connect(pricing_.tariffCombo_, &QComboBox::currentIndexChanged, this, [this]() {
        slotControls_.slot_.reset();
        fillEngineers();
        fillRooms();
        onParamsChanged();
    });
}

void ServiceWizardDialog::addSlotRows(QFormLayout* form) {
    slotControls_.roomCombo_ = new QComboBox(this);
    form->addRow(Format::ru("Зал"), slotControls_.roomCombo_);
    slotControls_.roomRow_ = slotControls_.roomCombo_;
    slotControls_.slotRows_.push_back(slotControls_.roomCombo_);

    const auto* hourly = dynamic_cast<const HourlyService*>(&service_);
    if (hourly != nullptr) {
        slotControls_.hoursSpin_ = new QDoubleSpinBox(this);
        slotControls_.hoursSpin_->setRange(Session::kMinHours, Session::kMaxHours);
        slotControls_.hoursSpin_->setSingleStep(0.5);
        slotControls_.hoursSpin_->setDecimals(1);
        slotControls_.hoursSpin_->setValue(2.0);
        slotControls_.hoursSpin_->setSuffix(Format::ru(" ч"));
        form->addRow(Format::ru("Длительность"), slotControls_.hoursSpin_);
        slotControls_.hoursRow_ = slotControls_.hoursSpin_;
    }

    slotControls_.engineerCombo_ = new QComboBox(this);
    form->addRow(Format::ru("Звукорежиссёр"), slotControls_.engineerCombo_);
    slotControls_.engineerRows_.push_back(slotControls_.engineerCombo_);

    if (const bool recording = hourly != nullptr && hourly->mode() == HourlyMode::RECORDING; recording) {
        slotControls_.producerCombo_ = new QComboBox(this);
        slotControls_.producerCombo_->addItem(Format::ru("Без продюсера"), 0);
        for (const Producer& p : context_.studio().queries().producers())
            slotControls_.producerCombo_->addItem(Format::ru("%1 (+%2 в час)").arg(Format::qs(p.getName()), Format::money(p.getHourlyRate())), p.getId());
        form->addRow(Format::ru("Продюсер"), slotControls_.producerCombo_);
        slotControls_.recordingRows_.push_back(slotControls_.producerCombo_);
    }
    if (hourly != nullptr) {
        slotControls_.equipmentList_ = new QListWidget(this);
        slotControls_.equipmentList_->setMaximumHeight(110);
        form->addRow(Format::ru("Аренда оборудования"), slotControls_.equipmentList_);
        slotControls_.slotRows_.push_back(slotControls_.equipmentList_);
        connect(slotControls_.equipmentList_, &QListWidget::itemChanged, this, &ServiceWizardDialog::onParamsChanged);
    }

    auto* slotBox = new QWidget(this);
    auto* slotLayout = new QHBoxLayout(slotBox);
    slotLayout->setContentsMargins(0, 0, 0, 0);
    slotControls_.slotButton_ = ui::iconButton(Format::ru("Выбрать дату и время"), QStringLiteral("calendar"), "secondary", themeManager_, slotBox);
    slotControls_.slotLabel_ = ui::label(Format::ru("Время не выбрано"), "caption", slotBox);
    slotLayout->addWidget(slotControls_.slotButton_);
    slotLayout->addWidget(slotControls_.slotLabel_, 1);
    form->addRow(Format::ru("Время *"), slotBox);
    slotControls_.slotRows_.push_back(slotBox);

    if (hourly != nullptr && hourly->mode() == HourlyMode::RECORDING) {
        brief_.trackTitleEdit_ = new QLineEdit(this);
        brief_.trackTitleEdit_->setPlaceholderText(Format::ru("По названию будет создан проект"));
        form->addRow(Format::ru("Название трека *"), brief_.trackTitleEdit_);
        brief_.trackTitleRow_ = brief_.trackTitleEdit_;
        brief_.genreEdit_ = new QLineEdit(this);
        form->addRow(Format::ru("Жанр"), brief_.genreEdit_);
        brief_.genreRow_ = brief_.genreEdit_;
    }

    fillRooms();
    fillEngineers();
    connect(slotControls_.roomCombo_, &QComboBox::currentIndexChanged, this, &ServiceWizardDialog::onRoomChanged);
    connect(slotControls_.engineerCombo_, &QComboBox::currentIndexChanged, this, [this]() { slotControls_.slot_.reset(); onParamsChanged(); });
    if (slotControls_.hoursSpin_ != nullptr)
        connect(slotControls_.hoursSpin_, &QDoubleSpinBox::valueChanged, this, [this]() { slotControls_.slot_.reset(); onParamsChanged(); });
    if (slotControls_.producerCombo_ != nullptr)
        connect(slotControls_.producerCombo_, &QComboBox::currentIndexChanged, this, &ServiceWizardDialog::onParamsChanged);
    if (pricing_.tracksSpin_ != nullptr)
        connect(pricing_.tracksSpin_, &QSpinBox::valueChanged, this, [this]() { slotControls_.slot_.reset(); onParamsChanged(); });
    if (pricing_.formatCombo_ != nullptr)
        connect(pricing_.formatCombo_, &QComboBox::currentIndexChanged, this, [this]() { slotControls_.slot_.reset(); updateVisibility(); onParamsChanged(); });
    connect(slotControls_.slotButton_, &QPushButton::clicked, this, &ServiceWizardDialog::onChooseSlot);
    fillEquipment();
}

void ServiceWizardDialog::addBriefRows(QFormLayout* form) {
    // Тариф со слотом («Песня в подарок») добавляет выбор зала, времени, название трека и минус
    addSlotRows(form);
    for (QWidget* w : slotControls_.slotRows_)
        if (w == slotControls_.equipmentList_) w->hide();

    if (brief_.trackTitleEdit_ == nullptr) {
        brief_.trackTitleEdit_ = new QLineEdit(this);
        form->addRow(Format::ru("Название трека *"), brief_.trackTitleEdit_);
        brief_.trackTitleRow_ = brief_.trackTitleEdit_;
    }
    if (brief_.genreEdit_ == nullptr) {
        brief_.genreEdit_ = new QLineEdit(this);
        form->addRow(Format::ru("Жанр *"), brief_.genreEdit_);
        brief_.genreRow_ = brief_.genreEdit_;
    }
    brief_.moodEdit_ = new QLineEdit(this);
    form->addRow(Format::ru("Настроение"), brief_.moodEdit_);
    brief_.referencesEdit_ = new QTextEdit(this);
    brief_.referencesEdit_->setMaximumHeight(kMaxCommentHeight);
    brief_.referencesEdit_->setPlaceholderText(Format::ru("Ссылки и названия треков-референсов"));
    form->addRow(Format::ru("Референсы"), brief_.referencesEdit_);
    brief_.deadlineEdit_ = new QDateEdit(QDate::currentDate().addDays(kDefaultDeadlineDays), this);
    brief_.deadlineEdit_->setCalendarPopup(true);
    brief_.deadlineEdit_->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    brief_.deadlineEdit_->setMinimumDate(QDate::currentDate());
    form->addRow(Format::ru("Желаемый срок"), brief_.deadlineEdit_);
}

void ServiceWizardDialog::addReleaseRows(QFormLayout* form) {
    release_.releaseTitleEdit_ = new QLineEdit(this);
    form->addRow(Format::ru("Название релиза *"), release_.releaseTitleEdit_);
    release_.artistEdit_ = new QLineEdit(this);
    form->addRow(Format::ru("Исполнитель *"), release_.artistEdit_);
    auto* platforms = new QWidget(this);
    auto* pl = new QVBoxLayout(platforms);
    pl->setContentsMargins(0, 0, 0, 0);
    for (const char* name : kPlatformNames) {
        auto* box = new QCheckBox(Format::ru(name), platforms);
        box->setChecked(true);
        release_.platformChecks_.push_back(box);
        pl->addWidget(box);
    }
    form->addRow(Format::ru("Площадки"), platforms);
    release_.releaseDateEdit_ = new QDateEdit(QDate::currentDate().addDays(kDefaultReleaseDays), this);
    release_.releaseDateEdit_->setCalendarPopup(true);
    release_.releaseDateEdit_->setDisplayFormat(QStringLiteral("dd.MM.yyyy"));
    release_.releaseDateEdit_->setMinimumDate(QDate::currentDate());
    form->addRow(Format::ru("Желаемая дата выхода"), release_.releaseDateEdit_);
}

void ServiceWizardDialog::addFileRows(QFormLayout* form) {
    const WizardTemplate tpl = service_.wizardTemplate();
    if (const bool wantsAudio = tpl == WizardTemplate::PER_TRACK_ORDER || tpl == WizardTemplate::RELEASE || tpl == WizardTemplate::BRIEF;
        wantsAudio) {
        auto* box = new QWidget(this);
        auto* layout = new QVBoxLayout(box);
        layout->setContentsMargins(0, 0, 0, 0);
        files_.audioList_ = new QListWidget(box);
        files_.audioList_->setMaximumHeight(110);
        layout->addWidget(files_.audioList_);
        files_.audioButtons_ = new QWidget(box);
        auto* bl = new QHBoxLayout(files_.audioButtons_);
        bl->setContentsMargins(0, 0, 0, 0);
        auto* add = ui::iconButton(Format::ru("Добавить файлы"), QStringLiteral("upload"), "secondary", themeManager_, files_.audioButtons_);
        auto* remove = ui::iconButton(Format::ru("Убрать"), QStringLiteral("trash"), "ghost", themeManager_, files_.audioButtons_);
        bl->addWidget(add);
        bl->addWidget(remove);
        bl->addStretch(1);
        layout->addWidget(files_.audioButtons_);
        form->addRow(Format::ru("Аудиофайлы"), box);
        files_.audioRows_.push_back(box);
        connect(add, &QPushButton::clicked, this, &ServiceWizardDialog::onAddAudio);
        connect(remove, &QPushButton::clicked, this, &ServiceWizardDialog::onRemoveAudio);
    }
    if (tpl == WizardTemplate::BRIEF) {
        files_.referenceRow_ = new QWidget(this);
        auto* rl = new QHBoxLayout(files_.referenceRow_);
        rl->setContentsMargins(0, 0, 0, 0);
        auto* pick = ui::iconButton(Format::ru("Выбрать файл"), QStringLiteral("file"), "secondary", themeManager_, files_.referenceRow_);
        files_.referenceLabel_ = ui::label(Format::ru("Файл не выбран (необязательно)"), "caption", files_.referenceRow_);
        rl->addWidget(pick);
        rl->addWidget(files_.referenceLabel_, 1);
        form->addRow(Format::ru("Файл-референс"), files_.referenceRow_);
        connect(pick, &QPushButton::clicked, this, &ServiceWizardDialog::onChooseReference);
    }
    if (tpl == WizardTemplate::RELEASE) {
        files_.coverRow_ = new QWidget(this);
        auto* cl = new QHBoxLayout(files_.coverRow_);
        cl->setContentsMargins(0, 0, 0, 0);
        auto* pick = ui::iconButton(Format::ru("Выбрать обложку"), QStringLiteral("file"), "secondary", themeManager_, files_.coverRow_);
        files_.coverLabel_ = ui::label(Format::ru("png или jpg"), "caption", files_.coverRow_);
        cl->addWidget(pick);
        cl->addWidget(files_.coverLabel_, 1);
        form->addRow(Format::ru("Обложка"), files_.coverRow_);
        connect(pick, &QPushButton::clicked, this, &ServiceWizardDialog::onChooseCover);
    }
}

const Tariff* ServiceWizardDialog::currentTariff() const {
    if (pricing_.tariffCombo_ == nullptr || pricing_.tariffCombo_->currentIndex() < 0) return nullptr;
    return &service_.tariff(pricing_.tariffCombo_->currentData().toInt());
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
        return pricing_.formatCombo_ != nullptr && !pricing_.formatCombo_->currentData().toBool();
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
    if (pricing_.tariffCombo_ != nullptr && pricing_.tariffCombo_->currentIndex() >= 0) p.tariffId = pricing_.tariffCombo_->currentData().toInt();
    if (pricing_.tracksSpin_ != nullptr) p.tracksCount = pricing_.tracksSpin_->value();
    if (pricing_.formatCombo_ != nullptr) p.online = pricing_.formatCombo_->currentData().toBool();
    if (slotControls_.hoursSpin_ != nullptr) p.hours = slotControls_.hoursSpin_->value();
    if (slotControls_.producerCombo_ != nullptr) p.producerId = slotControls_.producerCombo_->currentData().toInt();

    const Tariff* t = currentTariff();
    const bool slotted = service_.wizardTemplate() == WizardTemplate::SLOT ||
                         (service_.wizardTemplate() == WizardTemplate::PER_TRACK_ORDER && !p.online) ||
                         (t != nullptr && t->slotHours > 0.0);
    if (slotted && slotControls_.roomCombo_ != nullptr && slotControls_.roomCombo_->currentIndex() >= 0) p.roomId = slotControls_.roomCombo_->currentData().toInt();
    if (t != nullptr && t->slotHours > 0.0 && t->slotRoomId != 0) p.roomId = t->slotRoomId;
    if (slotted && slotControls_.equipmentList_ != nullptr) {
        for (int i = 0; i < slotControls_.equipmentList_->count(); ++i)
            if (slotControls_.equipmentList_->item(i)->checkState() == Qt::Checked)
                p.rentedEquipmentIds.push_back(slotControls_.equipmentList_->item(i)->data(Qt::UserRole).toInt());
    }
    return p;
}

void ServiceWizardDialog::fillRooms() {
    if (slotControls_.roomCombo_ == nullptr) return;
    const Tariff* t = currentTariff();
    const bool fixed = t != nullptr && t->slotHours > 0.0 && t->slotRoomId != 0;
    const auto* hourly = dynamic_cast<const HourlyService*>(&service_);
    slotControls_.roomCombo_->blockSignals(true);
    slotControls_.roomCombo_->clear();
    for (const StudioRoom& r : context_.studio().queries().rooms()) {
        if (fixed && r.getId() != t->slotRoomId) continue;
        if (!context_.studio().schedule().roomIsUsable(r.getId())) continue;
        QString text = Format::qs(r.getName());
        if (hourly != nullptr) {
            const double rate = hourly->mode() == HourlyMode::RECORDING ? r.getRecordingRatePerHour() : r.getRentalRatePerHour();
            text += Format::ru(" — %1 в час").arg(Format::money(rate));
        }
        slotControls_.roomCombo_->addItem(text, r.getId());
    }
    slotControls_.roomCombo_->blockSignals(false);
    fillEquipment();
}

void ServiceWizardDialog::fillEngineers() {
    if (slotControls_.engineerCombo_ == nullptr) return;
    slotControls_.engineerCombo_->blockSignals(true);
    slotControls_.engineerCombo_->clear();
    const std::optional<SessionType> type = slotType();
    std::optional<Skill> skill;
    if (type.has_value()) skill = requiredSkill(*type);
    slotControls_.engineerCombo_->addItem(Format::ru("Любой (умный подбор)"), 0);
    for (const SoundEngineer& e : context_.studio().queries().engineers()) {
        if (skill.has_value() && !e.hasSkill(*skill)) continue;
        slotControls_.engineerCombo_->addItem(Format::qs(e.getName()), e.getId());
    }
    slotControls_.engineerCombo_->blockSignals(false);
}

void ServiceWizardDialog::fillEquipment() {
    if (slotControls_.equipmentList_ == nullptr || slotControls_.roomCombo_ == nullptr) return;
    slotControls_.equipmentList_->blockSignals(true);
    slotControls_.equipmentList_->clear();
    if (slotControls_.roomCombo_->currentIndex() >= 0) {
        const StudioRoom& room = context_.studio().queries().rooms().get(slotControls_.roomCombo_->currentData().toInt());
        for (int eqId : room.equipmentIds()) {
            const Equipment& eq = context_.studio().queries().equipment().get(eqId);
            if (!eq.isWorking() || eq.getRentalFee() <= 0.0) continue;
            auto* item = new QListWidgetItem(Format::ru("%1 (+%2)").arg(Format::qs(eq.getModel()), Format::money(eq.getRentalFee())), slotControls_.equipmentList_);
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(Qt::Unchecked);
            item->setData(Qt::UserRole, eqId);
        }
    }
    slotControls_.equipmentList_->blockSignals(false);
}

void ServiceWizardDialog::updateVisibility() {
    using enum WizardTemplate;
    const bool slot = needsSlot();
    const std::optional<SessionType> type = slotType();
    const bool engineer = slot && type.has_value() && *type != SessionType::RENTAL;
    const Tariff* t = currentTariff();
    const bool roomFixed = t != nullptr && t->slotHours > 0.0 && t->slotRoomId != 0;
    const bool online = pricing_.formatCombo_ != nullptr && pricing_.formatCombo_->currentData().toBool();

    for (QWidget* w : slotControls_.slotRows_) {
        const bool isEquip = w == slotControls_.equipmentList_;
        const bool visible = slot && !(isEquip && service_.wizardTemplate() != SLOT);
        pricing_.form_->setRowVisible(w, visible && !(w == slotControls_.roomCombo_ && roomFixed));
    }
    for (QWidget* w : slotControls_.engineerRows_) pricing_.form_->setRowVisible(w, engineer);
    for (QWidget* w : slotControls_.recordingRows_) pricing_.form_->setRowVisible(w, slot);
    if (brief_.trackTitleRow_ != nullptr) {
        const bool titled = service_.wizardTemplate() == PER_TRACK_ORDER ? true : slot;
        pricing_.form_->setRowVisible(brief_.trackTitleRow_, titled);
    }
    if (brief_.genreRow_ != nullptr) {
        const bool genre = service_.wizardTemplate() == BRIEF || slot;
        pricing_.form_->setRowVisible(brief_.genreRow_, genre);
    }
    const WizardTemplate tpl = service_.wizardTemplate();
    for (QWidget* w : files_.audioRows_) {
        const bool visible = tpl == RELEASE || online || (tpl == BRIEF && slot);
        pricing_.form_->setRowVisible(w, visible);
    }
    if (tpl == BRIEF) {
        for (QWidget* w : { static_cast<QWidget*>(brief_.moodEdit_), static_cast<QWidget*>(brief_.referencesEdit_), static_cast<QWidget*>(brief_.deadlineEdit_), files_.referenceRow_ })
            if (w != nullptr) pricing_.form_->setRowVisible(w, !slot);
    }
    pricing_.noteLabel_->setText(slot ? Format::ru("Время бронируется в момент оплаты: до этого слот остаётся свободным для других.")
                             : Format::ru("Позиция попадёт в очередь заказов после оплаты."));
}

void ServiceWizardDialog::updatePrice() {
    try {
        const double price = context_.catalog().quotePrice(service_.getId(), currentParams(), clientId_);
        pricing_.priceLabel_->setText(Format::money(price));
    }
    catch (const StudioException&) {
        pricing_.priceLabel_->setText(Format::ru("—"));
    }
}

void ServiceWizardDialog::onParamsChanged() {
    if (slotControls_.slotLabel_ != nullptr) {
        slotControls_.slotLabel_->setText(slotControls_.slot_.has_value() ? Format::dateTime(*slotControls_.slot_) : Format::ru("Время не выбрано"));
    }
    updateVisibility();
    updatePrice();
}

void ServiceWizardDialog::onRoomChanged() {
    slotControls_.slot_.reset();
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
    q.engineerId = slotControls_.engineerCombo_ != nullptr ? slotControls_.engineerCombo_->currentData().toInt() : 0;
    q.skill = requiredSkill(*type);
    q.hours = service_.slotHours(params);
    q.clientId = clientId_;
    SlotPickerDialog dlg(context_, themeManager_, q, this);
    if (dlg.exec() != QDialog::Accepted || !dlg.choice().has_value()) return;

    const SlotChoice choice = *dlg.choice();
    if (slotControls_.roomCombo_ != nullptr && choice.roomId != params.roomId) {
        const int idx = slotControls_.roomCombo_->findData(choice.roomId);
        if (idx >= 0) {
            slotControls_.roomCombo_->blockSignals(true);
            slotControls_.roomCombo_->setCurrentIndex(idx);
            slotControls_.roomCombo_->blockSignals(false);
            fillEquipment();
        }
    }
    slotControls_.slot_ = choice.start;
    onParamsChanged();
}

void ServiceWizardDialog::onAddAudio() {
    const QStringList files = QFileDialog::getOpenFileNames(this, Format::ru("Выберите файлы"), QString(), audioFilter());
    for (const QString& f : files) {
        bool exists = false;
        for (int i = 0; i < files_.audioList_->count(); ++i)
            if (files_.audioList_->item(i)->data(Qt::UserRole).toString() == f) exists = true;
        if (exists) continue;
        auto* item = new QListWidgetItem(QFileInfo(f).fileName(), files_.audioList_);
        item->setData(Qt::UserRole, f);
        item->setToolTip(f);
    }
}

void ServiceWizardDialog::onRemoveAudio() const {
    qDeleteAll(files_.audioList_->selectedItems());
}

void ServiceWizardDialog::onChooseReference() {
    const QString f = QFileDialog::getOpenFileName(this, Format::ru("Файл-референс"), QString(), audioFilter());
    if (f.isEmpty()) return;
    files_.referencePath_ = f;
    files_.referenceLabel_->setText(QFileInfo(f).fileName());
}

void ServiceWizardDialog::onChooseCover() {
    const QString f = QFileDialog::getOpenFileName(this, Format::ru("Обложка"), QString(), Format::ru("Изображения (*.png *.jpg *.jpeg)"));
    if (f.isEmpty()) return;
    files_.coverPath_ = f;
    files_.coverLabel_->setText(QFileInfo(f).fileName());
}

QStringList ServiceWizardDialog::selectedPlatforms() const {
    QStringList names;
    for (const QCheckBox* box : release_.platformChecks_)
        if (box->isChecked()) names << box->text();
    return names;
}

std::map<std::string, std::string, std::less<>> ServiceWizardDialog::buildDetails() const {
    std::map<std::string, std::string, std::less<>> d;
    const auto put = [&d](const char* key, const QString& value) {
        if (!value.trimmed().isEmpty()) d[key] = Format::std8(value.trimmed());
    };
    if (brief_.trackTitleEdit_ != nullptr) put(DetailKey::kTrackTitle, brief_.trackTitleEdit_->text());
    if (brief_.genreEdit_ != nullptr) put(DetailKey::kGenre, brief_.genreEdit_->text());
    if (brief_.moodEdit_ != nullptr) put(DetailKey::kMood, brief_.moodEdit_->text());
    if (brief_.referencesEdit_ != nullptr) put(DetailKey::kReferences, brief_.referencesEdit_->toPlainText());
    if (brief_.deadlineEdit_ != nullptr && !needsSlot()) put(DetailKey::kDeadline, brief_.deadlineEdit_->date().toString(QStringLiteral("dd.MM.yyyy")));
    if (release_.releaseTitleEdit_ != nullptr) put(DetailKey::kReleaseTitle, release_.releaseTitleEdit_->text());
    if (release_.artistEdit_ != nullptr) put(DetailKey::kArtist, release_.artistEdit_->text());
    if (!release_.platformChecks_.empty()) put(DetailKey::kPlatforms, selectedPlatforms().join(QStringLiteral(", ")));
    if (release_.releaseDateEdit_ != nullptr) put(DetailKey::kReleaseDate, release_.releaseDateEdit_->date().toString(QStringLiteral("dd.MM.yyyy")));
    put(DetailKey::kComment, brief_.commentEdit_->toPlainText());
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
    const bool online = pricing_.formatCombo_ != nullptr && pricing_.formatCombo_->currentData().toBool();
    const WizardTemplate tpl = service_.wizardTemplate();
    if (const bool audioShown = tpl == WizardTemplate::RELEASE || online || (tpl == WizardTemplate::BRIEF && needsSlot());
        files_.audioList_ != nullptr && audioShown) {
        for (int i = 0; i < files_.audioList_->count(); ++i) add(FileRole::kAudio, files_.audioList_->item(i)->data(Qt::UserRole).toString());
    }
    if (!files_.referencePath_.isEmpty() && !needsSlot()) add(FileRole::kReference, files_.referencePath_);
    if (!files_.coverPath_.isEmpty()) add(FileRole::kCover, files_.coverPath_);
    return files;
}

NewOrderItem ServiceWizardDialog::buildItem() const {
    NewOrderItem item;
    item.serviceId = service_.getId();
    item.params = currentParams();
    if (needsSlot()) item.slotStart = slotControls_.slot_;
    if (slotControls_.engineerCombo_ != nullptr && needsSlot()) item.requestedEngineerId = slotControls_.engineerCombo_->currentData().toInt();
    item.details = buildDetails();
    item.files = buildFiles();
    return item;
}

void ServiceWizardDialog::onSubmit() {
    if (needsSlot() && !slotControls_.slot_.has_value()) {
        ui::error(this, Format::ru("Выберите дату и время"));
        return;
    }
    const NewOrderItem item = buildItem();
    const bool ok = ui::guarded(this, [this, &item]() { context_.checkout().addItem(item, context_.now()); });
    if (ok) accept();
}
