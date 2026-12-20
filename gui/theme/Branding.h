#pragma once
#include <string_view>

namespace branding {

    inline constexpr std::string_view kCurrencyCode = "BYN";
    inline constexpr std::string_view kStudioName = "SWIFOE Records";
    inline constexpr std::string_view kStudioTagline = "Запись. Сведение. Мастеринг.";
    inline constexpr std::string_view kAppSubtitle = "Информационная система студии звукозаписи";

    inline constexpr std::string_view kAboutParagraph1 =
        "SWIFOE Records — современная студия звукозаписи и пост-продакшна для артистов, групп и независимых продюсеров.";
    inline constexpr std::string_view kAboutParagraph2 =
        "Акустически подготовленные контрольная и тон-комнаты позволяют вести комфортную трекинговую запись, детальное сведение и финальный мастеринг под актуальные стриминговые и эфирные стандарты.";
    inline constexpr std::string_view kAboutParagraph3 =
        "Мы выстраиваем прозрачный процесс от первой репетиции и демо-сессии до готовых релизных файлов.";

    inline constexpr std::string_view kServiceRecordingTitle = "Запись и аренда";
    inline constexpr std::string_view kServiceRecordingDesc =
        "Запись вокала и инструментов со звукорежиссёром или аренда зала без работника: время выбираете сами в календаре.";

    inline constexpr std::string_view kServiceMixingTitle = "Сведение и мастеринг";
    inline constexpr std::string_view kServiceMixingDesc =
        "Онлайн или в студии: чистый баланс, динамика и финальная подготовка мастера под нужные площадки.";

    inline constexpr std::string_view kServiceMasteringTitle = "Тексты, биты, песня под ключ";
    inline constexpr std::string_view kServiceMasteringDesc =
        "Закажите текст, бит или готовую песню в подарок по брифу: звукорежиссёр возьмёт заказ в работу.";

    inline constexpr std::string_view kServiceRehearsalTitle = "Релиз на площадки";
    inline constexpr std::string_view kServiceRehearsalDesc =
        "Дистрибуция сингла или EP на стриминги: загрузите треки и обложку, остальное сделаем мы.";

    inline constexpr std::string_view kStep1Title = "1. Выберите услугу";
    inline constexpr std::string_view kStep1Desc =
        "Откройте каталог, укажите параметры и время: цена со скидкой считается сразу.";

    inline constexpr std::string_view kStep2Title = "2. Оплатите заказ";
    inline constexpr std::string_view kStep2Desc =
        "Оплата картой в «Моих покупках» закрепляет слот в расписании и подбирает звукорежиссёра.";

    inline constexpr std::string_view kStep3Title = "3. Приходите и получайте результат";
    inline constexpr std::string_view kStep3Desc =
        "Работайте в студии в назначенное время и слушайте версии треков прямо в программе.";

    inline constexpr std::string_view kPricingDisclaimer =
        "Итоговая стоимость зависит от типа сессии и скидки клиента.";

    inline constexpr std::string_view kAddress = "г. Минск, ул. Примерная, 1";
    inline constexpr std::string_view kPhone = "+375 (29) 000-00-00";
    inline constexpr std::string_view kEmail = "hello@swifoerecords.example";
    inline constexpr std::string_view kWorkingHoursText = "Ежедневно с 08:00 до 24:00";

}