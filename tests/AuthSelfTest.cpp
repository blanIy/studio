#include <format>
#include <cassert>
#include <filesystem>
#include <iostream>
#include <string>

#include "AuthService.h"
#include "DateTime.h"
#include "Exceptions.h"
#include "PasswordHasher.h"
#include "PasswordPolicy.h"
#include "Permissions.h"
#include "Person.h"
#include "Sha256.h"
#include "Storage.h"
#include "Studio.h"

namespace {

    template <typename Ex, typename Fn>
    void expectThrows(Fn&& fn) {
        bool caught = false;
        try {
            fn();
        }
        catch (const Ex&) {
            caught = true;
        }
        assert(caught);
    }

    void testSha256() {
        assert(sha256Hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
        assert(sha256Hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    }

    void testPasswordPolicy() {
        assert(PasswordPolicy::validateLogin("1user").size() == 1);
        assert(PasswordPolicy::validateLogin("ab").size() == 1);
        assert(PasswordPolicy::validateLogin("user-1").size() == 1);
        assert(PasswordPolicy::validateLogin("valid_user1").empty());
        assert(PasswordPolicy::validateLogin("gleb@mail.ru").empty());
        assert(PasswordPolicy::validateLogin("first.last+1@mail.by").empty());
        assert(!PasswordPolicy::validateLogin("gleb@mail").empty());
        assert(!PasswordPolicy::validateLogin("@mail.ru").empty());
        assert(!PasswordPolicy::validateLogin("a@@mail.ru").empty());
        assert(!PasswordPolicy::validateLogin("gl eb@mail.ru").empty());

        assert(!PasswordPolicy::validatePassword("alex", "Ab1!xyz", "Ab1!xyz").empty());
        assert(!PasswordPolicy::validatePassword("alex", std::string(65, 'A') + "b1!", std::string(65, 'A') + "b1!").empty());
        assert(!PasswordPolicy::validatePassword("alex", "abcdef1!", "abcdef1!").empty());
        assert(!PasswordPolicy::validatePassword("alex", "ABCDEF1!", "ABCDEF1!").empty());
        assert(!PasswordPolicy::validatePassword("alex", "Abcdefg!", "Abcdefg!").empty());
        assert(!PasswordPolicy::validatePassword("alex", "Abcdefg1", "Abcdefg1").empty());
        assert(!PasswordPolicy::validatePassword("alex", "Abcd 12!", "Abcd 12!").empty());
        assert(!PasswordPolicy::validatePassword("alex", "MyAlex1!", "MyAlex1!").empty());
        assert(!PasswordPolicy::validatePassword("alex", "Qwerty123", "Qwerty123").empty());
        assert(!PasswordPolicy::validatePassword("alex", "Strong1!", "Strong2!").empty());

        const auto multi = PasswordPolicy::validatePassword("alex", "alex", "other");
        assert(multi.size() >= 4);

        assert(PasswordPolicy::validatePassword("alex", "V@lidPass1", "V@lidPass1").empty());
        assert(PasswordPolicy::strengthScore("V@lidPass123") >= 3);
    }

    void testCurrentUserSurvivesNewAccounts() {
        Studio studio;
        AuthService auth(studio);
        auth.bootstrapAdmin("root_admin", "Str0ng@Pass", "Str0ng@Pass");
        auth.login("root_admin", "Str0ng@Pass", DateTime(2026, 12, 3, 10, 0));
        for (int i = 0; i < 6; ++i) {
            auth.createStaffAccount(std::format("second_{}", std::to_string(i)), "An0ther@Pass1", Role::ADMIN, 0);
        }
        assert(auth.currentUser() != nullptr);
        assert(auth.currentUser()->getLogin() == "root_admin");
        auth.require(Permission::ManageUsers);
    }

    void testAuthLockoutAndStorage() {
        Studio studio;
        AuthService auth(studio);
        assert(auth.needsBootstrap());

        auth.bootstrapAdmin("admin", "Studio@2026", "Studio@2026");
        assert(!auth.needsBootstrap());

        expectThrows<WeakPasswordException>([&auth] {
            auth.registerClientAccount("ivan_k", "weak", "weak",
                Client(0, "Иван Ковалёв", "+375291112233", "ivan@test.by", "Band", 0));
            });
        assert(studio.clients().empty());

        auth.registerClientAccount("ivan_k", "Client@2026", "Client@2026",
            Client(0, "Иван Ковалёв", "+375291112233", "ivan@test.by", "Band", 5));
        assert(studio.clients().size() == 1);

        const DateTime t0(2026, 12, 1, 10, 0);
        for (int i = 0; i < 4; ++i) {
            expectThrows<AuthenticationException>([&auth, &t0] {
                auth.login("ivan_k", "Wrong@2026", t0);
                });
        }
        expectThrows<AccountLockedException>([&auth, &t0] {
            auth.login("ivan_k", "Wrong@2026", t0);
            });

        expectThrows<AccountLockedException>([&auth, &t0] {
            auth.login("ivan_k", "Client@2026", t0.plusMinutes(2));
            });

        const User& logged = auth.login("IVAN_K", "Client@2026", t0.plusMinutes(6));
        assert(logged.getRole() == Role::CLIENT);
        assert(logged.getFailedAttempts() == 0);

        expectThrows<PermissionDeniedException>([&auth] {
            auth.require(Permission::ManageUsers);
            });
        auth.require(Permission::RequestBooking);

        auth.changePassword("Client@2026", "NewClient@2026", "NewClient@2026");
        auth.logout();

        expectThrows<AuthenticationException>([&auth, &t0] {
            auth.login("ivan_k", "Client@2026", t0.plusMinutes(7));
            });

        const std::string tmpFile = "auth_selftest_tmp.txt";
        Storage::save(studio, tmpFile);

        Studio loaded;
        Storage::load(loaded, tmpFile);
        std::filesystem::remove(tmpFile);

        AuthService loadedAuth(loaded);
        const User& afterLoad = loadedAuth.login("ivan_k", "NewClient@2026", t0.plusMinutes(8));
        assert(afterLoad.getLogin() == "ivan_k");
        assert(afterLoad.getLinkedPersonId() == 1);
    }

}

int main() {
    testSha256();
    testPasswordPolicy();
    testAuthLockoutAndStorage();
    testCurrentUserSurvivesNewAccounts();
    std::cout << "OK\n";
    return 0;
}