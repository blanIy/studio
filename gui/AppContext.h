#pragma once
#include <filesystem>

#include "DemoData.h"
#include <string>

#include <QDateTime>
#include <QString>

#include "AdminService.h"
#include "AuditService.h"
#include "AuthService.h"
#include "BookingService.h"
#include "CheckoutService.h"
#include "DateTime.h"
#include "EquipmentFailureService.h"
#include "MockPaymentGateway.h"
#include "NotificationService.h"
#include "OrderService.h"
#include "ReportService.h"
#include "ServiceCatalog.h"
#include "Studio.h"
#include "TrackService.h"

class AppContext {
public:
    static constexpr const char* kDefaultDataFileName = "studio_data.txt";
    static constexpr const char* kDefaultLogFileName = "studio.log";
    static constexpr const char* kDefaultMediaDirName = "media";

    explicit AppContext(const std::filesystem::path& baseDir);

    bool dataFileExists() const;
    void load();
    void resetEmpty();
    void save() const;
    bool saveQuietly() const noexcept;
    QString backupDataFile() const;

    DateTime now() const;
    static DateTime toCoreDateTime(const QDateTime& qdt);
    static QDateTime toQDateTime(const DateTime& dt);

    Studio& studio() noexcept { return studio_; }
    const Studio& studio() const noexcept { return studio_; }

    AuthService& auth() noexcept { return auth_; }
    const AuthService& auth() const noexcept { return auth_; }

    TrackService& tracks() noexcept { return tracks_; }
    const TrackService& tracks() const noexcept { return tracks_; }

    BookingService& bookings() noexcept { return bookings_; }
    const BookingService& bookings() const noexcept { return bookings_; }

    ServiceCatalog& catalog() noexcept { return catalog_; }
    CheckoutService& checkout() noexcept { return checkout_; }
    OrderService& orders() noexcept { return orders_; }
    NotificationService& notifications() noexcept { return notifications_; }
    EquipmentFailureService& failures() noexcept { return failures_; }
    ReportService& reports() noexcept { return reports_; }
    AuditService& audit() noexcept { return audit_; }
    AdminService& admin() noexcept { return admin_; }
    MockPaymentGateway& gateway() noexcept { return gateway_; }

    // Идентификатор клиента или звукорежиссёра, с которым связана текущая учётная запись (0 у администратора).
    bool loggedIn() const { return auth_.currentUser() != nullptr; }
    int currentPersonId() const;
    Role currentRole() const;
    // Действия при входе: напоминания за 24 часа и закрытие неотвеченных предложений переноса.
    void onLoggedIn();
    // Демонстрационные данные: залы, персонал, каталог из 7 услуг и учётные записи.
    void seedDemo();
    // Дополнительные демо-данные (клиенты, персонал, заказы). Безопасно вызывать повторно.
    ExtendedSeedResult seedExtendedDemo();

    QString dataFilePath() const;
    QString currentUserDisplayName() const;

private:
    std::filesystem::path dataFilePath_;
    std::filesystem::path logFilePath_;
    Studio studio_;
    AuthService auth_;
    TrackService tracks_;
    BookingService bookings_;
    ServiceCatalog catalog_;
    CheckoutService checkout_;
    OrderService orders_;
    NotificationService notifications_;
    EquipmentFailureService failures_;
    ReportService reports_;
    AuditService audit_;
    AdminService admin_;
    MockPaymentGateway gateway_;
};