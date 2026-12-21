#include <filesystem>

#include <QApplication>
#include <QCoreApplication>
#include <QDialog>
#include <QMessageBox>
#include <QObject>

#include "AppContext.h"
#include "ComboPopupFix.h"
#include "Branding.h"
#include "DemoData.h"
#include "Exceptions.h"
#include "LoginDialog.h"
#include "MainWindow.h"
#include "RegisterDialog.h"
#include "ThemeManager.h"
#include "User.h"

namespace {

    bool loadInitialDatabase(AppContext& context) {
        if (!context.dataFileExists()) {
            context.resetEmpty();
            return true;
        }

        try {
            context.load();
            return true;
        }
        catch (const FileException& e) {
            const auto res = QMessageBox::critical(
                nullptr,
                QString::fromUtf8("Ошибка чтения файла данных"),
                QString::fromUtf8("%1\n\nСоздать новую базу (старый файл будет сохранён как резервная копия)?")
                .arg(QString::fromUtf8(e.what())),
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No);
            if (res != QMessageBox::Yes) {
                return false;
            }
            try {
                const QString backupPath = context.backupDataFile();
                QMessageBox::information(
                    nullptr,
                    QString::fromUtf8("Резервная копия создана"),
                    QString::fromUtf8("Старый файл сохранён как:\n%1").arg(backupPath));
                context.resetEmpty();
                return true;
            }
            catch (const StudioException& backupErr) {
                QMessageBox::critical(
                    nullptr,
                    QString::fromUtf8("Ошибка резервного копирования"),
                    QString::fromUtf8(backupErr.what()));
                return false;
            }
        }
        catch (const DataCorruptionException& e) {
            const auto res = QMessageBox::critical(
                nullptr,
                QString::fromUtf8("Повреждённый файл данных"),
                QString::fromUtf8("%1\n\nСоздать новую базу (старый файл будет сохранён как резервная копия)?")
                .arg(QString::fromUtf8(e.what())),
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No);
            if (res != QMessageBox::Yes) {
                return false;
            }
            try {
                const QString backupPath = context.backupDataFile();
                QMessageBox::information(
                    nullptr,
                    QString::fromUtf8("Резервная копия создана"),
                    QString::fromUtf8("Старый файл сохранён как:\n%1").arg(backupPath));
                context.resetEmpty();
                return true;
            }
            catch (const StudioException& backupErr) {
                QMessageBox::critical(
                    nullptr,
                    QString::fromUtf8("Ошибка резервного копирования"),
                    QString::fromUtf8(backupErr.what()));
                return false;
            }
        }
        catch (const StudioException& e) {
            QMessageBox::critical(nullptr, QString::fromUtf8("Ошибка загрузки"), QString::fromUtf8(e.what()));
            return false;
        }
    }

}

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QString::fromUtf8(branding::kStudioName.data(),
        static_cast<int>(branding::kStudioName.size())));

    ComboPopupFix comboPopupFix(&app);
    app.installEventFilter(&comboPopupFix);

    ThemeManager themeManager(app);

    const auto exeDir = std::filesystem::path(QCoreApplication::applicationDirPath().toStdWString());
    AppContext context(exeDir);

    if (!loadInitialDatabase(context)) {
        return 0;
    }

    MainWindow mainWindow(context, themeManager);

    QObject::connect(&mainWindow, &MainWindow::loginRequested, [&context, &themeManager, &mainWindow](Role initialRole) {
        LoginDialog dlg(context, themeManager, &mainWindow);
        dlg.setInitialRole(initialRole);
        if (dlg.exec() == QDialog::Accepted) {
            mainWindow.rebuildForCurrentUser();
        }
        });

    mainWindow.showGuestMode();
    mainWindow.show();

    if (context.auth().needsBootstrap()) {
        const auto answer = QMessageBox::information(
            &mainWindow,
            QString::fromUtf8("Первичная настройка"),
            QString::fromUtf8("В базе ещё нет учётных записей. Создать учётную запись администратора сейчас?"),
            QMessageBox::Yes | QMessageBox::No,
            QMessageBox::Yes);
        if (answer == QMessageBox::Yes) {
            const auto demo = QMessageBox::question(
                &mainWindow,
                QString::fromUtf8("Демонстрационные данные"),
                QString::fromUtf8("Загрузить демонстрационные данные: залы, клиентов, звукорежиссёров, каталог из 7 услуг, около 40 заказов и тестовые учётные записи "
                                  "(пароль для всех: %1)?\n\nБез них каталог будет пустым, и его придётся заполнить вручную.")
                    .arg(QString::fromUtf8(kDemoAccountSecret)),
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::Yes);
            if (demo == QMessageBox::Yes) {
                try {
                    context.seedDemo();
                    context.save();
                    mainWindow.showGuestMode();
                }
                catch (const StudioException& e) {
                    QMessageBox::critical(&mainWindow, QString::fromUtf8("Демонстрационные данные"), QString::fromUtf8(e.what()));
                }
            }
            RegisterDialog regDlg(context, themeManager, true, &mainWindow);
            if (regDlg.exec() == QDialog::Accepted) {
                LoginDialog loginDlg(context, themeManager, &mainWindow);
                loginDlg.setInitialRole(Role::ADMIN);
                if (loginDlg.exec() == QDialog::Accepted) {
                    mainWindow.rebuildForCurrentUser();
                }
            }
        }
    }

    return QApplication::exec();
}