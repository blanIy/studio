#pragma once
#include <functional>
#include <optional>
#include <vector>

#include <QDialog>
#include <QString>

#include "CheckoutService.h"
#include "DateTime.h"

class QCheckBox;
class QComboBox;
class QDateEdit;
class QDoubleSpinBox;
class QFormLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QSpinBox;
class QTextEdit;
class AppContext;
class Service;
class ThemeManager;

// Мастер заказа услуги. Форму определяет шаблон услуги (SLOT, PER_TRACK_ORDER, BRIEF, RELEASE).
// Расчёта в мастере нет: цену показывает ядро (ServiceCatalog::quotePrice), результат — позиция «Не оплачено».
class ServiceWizardDialog : public QDialog {
    Q_OBJECT
public:
    ServiceWizardDialog(AppContext& context, ThemeManager& themeManager, int serviceId, QWidget* parent = nullptr);

private slots:
    void onParamsChanged();
    void onChooseSlot();
    void onRoomChanged();
    void onAddAudio();
    void onRemoveAudio() const;
    void onChooseReference();
    void onChooseCover();
    void onSubmit();

private:
    void buildHeader(QWidget* content);
    void buildForm(QFormLayout* form);
    void addTariffRow(QFormLayout* form);
    void addSlotRows(QFormLayout* form);
    void addBriefRows(QFormLayout* form);
    void addReleaseRows(QFormLayout* form);
    void addFileRows(QFormLayout* form);
    void fillRooms();
    void fillEngineers();
    void fillEquipment();
    void updateVisibility();
    void updatePrice();

    bool needsSlot() const;
    const Tariff* currentTariff() const;
    ServiceParams currentParams() const;
    NewOrderItem buildItem() const;
    std::map<std::string, std::string, std::less<>> buildDetails() const;
    std::vector<OrderFile> buildFiles() const;
    std::optional<SessionType> slotType() const;
    QStringList selectedPlatforms() const;

    AppContext& context_;
    ThemeManager& themeManager_;
    const Service& service_;
    int clientId_ = 0;


    struct PricingControls {
        QFormLayout* form_ = nullptr;
        QComboBox* tariffCombo_ = nullptr;
        QComboBox* formatCombo_ = nullptr;
        QSpinBox* tracksSpin_ = nullptr;
        QLabel* priceLabel_ = nullptr;
        QLabel* noteLabel_ = nullptr;
        QPushButton* submitBtn_ = nullptr;
        QWidget* formatRow_ = nullptr;
        QWidget* tracksRow_ = nullptr;
    };
    PricingControls pricing_;

    struct SlotControls {
        QComboBox* roomCombo_ = nullptr;
        QDoubleSpinBox* hoursSpin_ = nullptr;
        QComboBox* engineerCombo_ = nullptr;
        QComboBox* producerCombo_ = nullptr;
        QListWidget* equipmentList_ = nullptr;
        QPushButton* slotButton_ = nullptr;
        QLabel* slotLabel_ = nullptr;
        std::optional<DateTime> slot_;
        std::vector<QWidget*> slotRows_;
        std::vector<QWidget*> engineerRows_;
        std::vector<QWidget*> recordingRows_;
        QWidget* hoursRow_ = nullptr;
        QWidget* roomRow_ = nullptr;
    };
    SlotControls slotControls_;

    struct BriefControls {
        QLineEdit* trackTitleEdit_ = nullptr;
        QLineEdit* genreEdit_ = nullptr;
        QLineEdit* moodEdit_ = nullptr;
        QTextEdit* referencesEdit_ = nullptr;
        QDateEdit* deadlineEdit_ = nullptr;
        QTextEdit* commentEdit_ = nullptr;
        QWidget* trackTitleRow_ = nullptr;
        QWidget* genreRow_ = nullptr;
    };
    BriefControls brief_;

    struct ReleaseControls {
        QLineEdit* releaseTitleEdit_ = nullptr;
        QLineEdit* artistEdit_ = nullptr;
        std::vector<QCheckBox*> platformChecks_;
        QDateEdit* releaseDateEdit_ = nullptr;
    };
    ReleaseControls release_;

    struct FileControls {
        QListWidget* audioList_ = nullptr;
        QWidget* audioButtons_ = nullptr;
        QLabel* referenceLabel_ = nullptr;
        QString referencePath_;
        QWidget* referenceRow_ = nullptr;
        QLabel* coverLabel_ = nullptr;
        QString coverPath_;
        QWidget* coverRow_ = nullptr;
        std::vector<QWidget*> audioRows_;
    };
    FileControls files_;


};
