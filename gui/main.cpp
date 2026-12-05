#include <filesystem>

#include <QApplication>
#include <QCoreApplication>
#include <QFile>
#include <QMessageBox>
#include <QObject>
#include <QStyleHints>

#include "AppContext.h"
#include "Exceptions.h"
#include "LoginWindow.h"
#include "MainWindow.h"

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
    app.setApplicationName(QStringLiteral("RecordingStudio"));

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    if (auto* hints = app.styleHints()) {
        hints->setColorScheme(Qt::ColorScheme::Light);
    }
#endif
    app.setStyle(QStringLiteral("Fusion"));

    QFile qssFile(QStringLiteral(":/style.qss"));
    if (qssFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        app.setStyleSheet(QString::fromUtf8(qssFile.readAll()));
    }

    const std::filesystem::path exeDir = std::filesystem::path(QCoreApplication::applicationDirPath().toStdWString());
    AppContext context(exeDir);

    if (!loadInitialDatabase(context)) {
        return 0;
    }

    LoginWindow loginWindow(context);
    MainWindow mainWindow(context);

    QObject::connect(&loginWindow, &LoginWindow::loginSucceeded, [&]() {
        loginWindow.hide();
        mainWindow.rebuildForCurrentUser();
        mainWindow.show();
        });

    QObject::connect(&mainWindow, &MainWindow::logoutRequested, [&]() {
        mainWindow.hide();
        loginWindow.prepareForShow();
        loginWindow.show();
        });

    loginWindow.prepareForShow();
    loginWindow.show();

    return app.exec();
}