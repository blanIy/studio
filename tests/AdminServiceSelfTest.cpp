#ifdef NDEBUG
#error AdminServiceSelfTest requires enabled assertions; use the CMake test target.
#endif
#include <cassert>
#include <iostream>

#include "AdminService.h"
#include "AuthService.h"
#include "DemoData.h"
#include "Exceptions.h"
#include "Studio.h"

namespace {

template <typename E, typename F>
bool throwsAs(F&& f) {
    try {
        f();
    }
    catch (const E&) {
        return true;
    }
    return false;
}

}  // namespace

int main() {
    Studio st;
    seedDemoData(st);
    seedDemoAccounts(st);
    AuthService auth(st);
    AdminService admin(st, auth);
    const DateTime now(2026, 12, 16, 10, 0);

    // Без входа права не даны
    assert((throwsAs<PermissionDeniedException>(
        [&admin] { admin.addRoom("Зал C", 40, 30); })));

    const std::string adminSecret = "Admin#2026x";
    auth.bootstrapAdmin("studio_admin", adminSecret, adminSecret);
    auth.login("studio_admin", adminSecret, now);

    // Звукорежиссёры: добавить, изменить ставку и процент, удалить
    EngineerForm form;
    form.name = "Павел Орлов";
    form.phone = "+375291234567";
    form.email = "orlov@studio.by";
    form.skills = SkillSet{Skill::RECORDING, Skill::MIXING};
    form.payRatePerHour = 30.0;
    form.perTrackPercent = 45.0;
    form.experienceYears = 3;
    const int engId = admin.addEngineer(form);
    assert(st.queries().engineers().get(engId).getPayRatePerHour() == 30.0);
    form.payRatePerHour = 28.5;
    admin.updateEngineer(engId, form);
    assert(st.queries().engineers().get(engId).getPayRatePerHour() == 28.5);
    form.payRatePerHour = -1.0;
    assert((throwsAs<ValidationException>([&admin, &engId, &form] { admin.updateEngineer(engId, form); })));
    assert(st.queries().engineers().get(engId).getPayRatePerHour() == 28.5);  // при ошибке без изменений
    admin.removeEngineer(engId);

    // Цены залов
    const int roomId = admin.addRoom("Зал C", 45.0, 35.0);
    admin.updateRoomRates(roomId, 55.0, 38.0);
    assert(st.queries().rooms().get(roomId).getRecordingRatePerHour() == 55.0);
    const int eq = admin.addEquipment("Test mic", EquipmentType::MIC, 5.0, false);
    admin.installEquipment(roomId, eq);
    assert((throwsAs<ConstraintViolationException>([&admin, &roomId] { admin.removeRoom(roomId); })));
    admin.uninstallEquipment(roomId, eq);
    admin.removeRoom(roomId);
    admin.removeEquipment(eq);

    // Клиент: скидка 0..50
    const int clientId = st.queries().clients().begin()->getId();
    admin.updateClient(clientId, "Иван Петров", "+375291112233", "ivan@mail.by", "Северный ветер", 15.0);
    assert(st.queries().clients().get(clientId).getDiscountPercent() == 15.0);
    assert((throwsAs<ValidationException>(
        [&admin, &clientId] { admin.updateClient(clientId, "Иван Петров", "+375291112233", "ivan@mail.by", "Северный ветер", 90.0); })));

    // Пароль и удаление пользователей
    const User* volkov = st.queries().users().findIf([](const User& u) { return u.getLogin() == "volkov"; });
    assert(volkov != nullptr);
    const int volkovId = volkov->getId();
    assert((throwsAs<WeakPasswordException>([&admin, &volkovId] { admin.resetPassword(volkovId, "123"); })));
    admin.resetPassword(volkovId, "NewPass#2027");
    admin.removeUser(volkovId);
    const int adminId = auth.currentUser()->getId();
    assert((throwsAs<ConstraintViolationException>([&admin, &adminId] { admin.removeUser(adminId); })));

    // Клиент не может вызывать операции администратора
    auth.logout();
    auth.login("anna_sokolova", kDemoAccountSecret, now);
    assert((throwsAs<PermissionDeniedException>([&admin] { admin.addRoom("Зал D", 40, 30); })));
    assert((throwsAs<PermissionDeniedException>([&admin, &now] { admin.cancelSession(1, "тест", now); })));

    std::cout << "AdminServiceSelfTest OK\n";
    return 0;
}
