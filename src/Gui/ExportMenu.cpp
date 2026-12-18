/*
 *  SPDX-FileCopyrightText: 2015 Boudhayan Gupta <bgupta@kde.org>
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "ExportMenu.h"
#include "CaptureWindow.h"
#include "OcrManager.h"
#include "SpectacleCore.h"
#include "WidgetWindowUtils.h"
#include "settings.h"

#include <KApplicationTrader>
#include <KIO/ApplicationLauncherJob>
#include <KIO/JobUiDelegateFactory>
#include <KIO/OpenFileManagerWindowJob>
#include <KIO/OpenUrlJob>
#include <KLocalizedString>
#include <KNotificationJobUiDelegate>
#include <KStandardActions>
#include <KStandardShortcut>

#include <QJsonArray>
#include <QPrintDialog>
#include <QPrinter>
#include <QTimer>
#include <QWindow>
#include <chrono>

using namespace std::chrono_literals;
using namespace Qt::StringLiterals;

static ExportMenu *s_instance = nullptr;

// What an export menu entry acts on: the capture the overlay is accepted into when the menu is
// opened from the overlay, otherwise the current export subject. Nothing when there is none.
static std::optional<ExportManager::ExportTarget> menuTarget(QWidget *menu)
{
    auto core = SpectacleCore::instance();
    if (qobject_cast<CaptureWindow *>(getWidgetTransientParent(menu))) {
        return core->acceptOverlayForExport();
    }
    if (core->videoMode() || !core->hasExportSubject()) {
        return std::nullopt;
    }
    auto target = core->exportTarget();
    if (target.image.isNull()) {
        return std::nullopt;
    }
    return target;
}

// Opens the target in other applications: its own file when that is saved and unchanged,
// otherwise a temporary copy that stays until the launch has finished.
static void launchWith(KIO::ApplicationLauncherJob *job, const ExportManager::ExportTarget &target)
{
    std::shared_ptr<QFile> lease;
    QUrl url = !target.dirty && target.saveUrl.isLocalFile() ? target.saveUrl : QUrl();
    if (url.isEmpty()) {
        lease = ExportManager::instance()->tempLease(target);
        if (!lease) {
            job->deleteLater();
            return;
        }
        url = QUrl::fromLocalFile(lease->fileName());
    }
    QObject::connect(job, &KJob::finished, job, [lease] {});
    job->setUrls({url});
    job->start();
}

ExportMenu::ExportMenu(QWidget *parent)
    : SpectacleMenu(parent)
#ifdef PURPOSE_FOUND
    , mPurposeMenu(new Purpose::Menu)
#endif
{
    setTitle(i18nc("@title:menu", "Export"));
    setIcon(QIcon::fromTheme(u"document-share"_s));
    addAction(QIcon::fromTheme(u"document-open-folder"_s), i18n("Open Default Screenshots Folder"), this, &ExportMenu::openScreenshotsFolder);
    addAction(KStandardActions::print(this, &ExportMenu::openPrintDialog, this));

    createOcrLanguageSubmenu();

#ifdef PURPOSE_FOUND
    loadPurposeMenu();
#endif

    addSeparator();
    getKServiceItems();
}

ExportMenu::~ExportMenu()
{
    s_instance = nullptr;
}

ExportMenu *ExportMenu::instance()
{
    if (!s_instance && SpectacleCore::instance()) {
        s_instance = new ExportMenu;
        // We have to destroy this after SpectacleCore to ensure that destructors
        // are called. We don't just rely on smart pointers because they won't delete
        // the menus at the right time and cause a crash while quitting.
        connect(SpectacleCore::instance(), &QObject::destroyed, qApp, [] {
            if (s_instance) {
                delete s_instance;
            }
        });
    }
    return s_instance;
}

void ExportMenu::getKServiceItems()
{
    // populate all locally installed applications and services
    // which can handle images first

    const KService::List services = KApplicationTrader::queryByMimeType(u"image/png"_s);

    for (auto service : services) {
        const QString name = service->name().replace('&'_L1, "&&"_L1);
        QAction *action = new QAction(QIcon::fromTheme(service->icon()), name, this);

        connect(action, &QAction::triggered, this, [this, service]() {
            const auto target = menuTarget(this);
            if (!target) {
                return;
            }
            auto *job = new KIO::ApplicationLauncherJob(service);
            auto *delegate = new KNotificationJobUiDelegate;
            delegate->setAutoErrorHandlingEnabled(true);
            job->setUiDelegate(delegate);
            launchWith(job, *target);
        });
        addAction(action);
    }

    // now let the user manually chose an application to open the
    // image with

    addSeparator();

    QAction *openWith = new QAction(i18nc("@action:button open screenshot in other application", "Other Application…"), this);
    openWith->setShortcuts(KStandardShortcut::open());

    connect(openWith, &QAction::triggered, this, [this]() {
        const auto target = menuTarget(this);
        if (!target) {
            return;
        }
        auto job = new KIO::ApplicationLauncherJob;
        job->setUiDelegate(KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled, window()));
        launchWith(job, *target);
    });
    addAction(openWith);
}

#ifdef PURPOSE_FOUND
void ExportMenu::loadPurposeMenu()
{
    // attach the menu
    auto purposeMenu = mPurposeMenu.get();
    QAction *purposeMenuAction = addMenu(purposeMenu);
    purposeMenuAction->setObjectName("purposeMenuAction");
    purposeMenuAction->setText(i18n("Share"));
    purposeMenuAction->setIcon(QIcon::fromTheme(u"document-share"_s));

    // set up the callback signal
    connect(purposeMenu, &Purpose::Menu::finished, this, [this](const QJsonObject &output, int error, const QString &message) {
        // The receiving plugin has read the shared copy.
        mSharedFile.reset();
        if (error) {
            Q_EMIT imageShared(error, message);
        } else {
            Q_EMIT imageShared(error, output[u"url"_s].toString());
        }
    });

    connect(purposeMenu, &QMenu::aboutToShow, this, [this]() {
        loadPurposeItems();
        setWidgetTransientParentToWidget(mPurposeMenu.get(), this);
    });

    connect(purposeMenu, &Purpose::Menu::aboutToShare, this, [this]() {
        // The image is fixed when sharing starts: accepted from the overlay so no unwanted part of
        // the screen is shared, and copied so later edits do not change what is being shared.
        mSharedFile.reset();
        const auto target = menuTarget(this);
        mSharedFile = target ? ExportManager::instance()->tempLease(*target) : nullptr;
        const QJsonArray urls = mSharedFile ? QJsonArray{QUrl::fromLocalFile(mSharedFile->fileName()).toString()} : QJsonArray{};
        mPurposeMenu->model()->setInputData({{u"mimeType"_s, u"image/png"_s}, {u"urls"_s, urls}});
        mPurposeMenu->model()->setPluginType(u"Export"_s);
    });
}

void ExportMenu::loadPurposeItems()
{
    // Sharing always offers a PNG; which file is decided when a destination is picked.
    mPurposeMenu->model()->setInputData({{u"mimeType"_s, u"image/png"_s}, {u"urls"_s, QJsonArray{}}});
    mPurposeMenu->model()->setPluginType(u"Export"_s);
    mPurposeMenu->reload();
}
#endif

void ExportMenu::openScreenshotsFolder()
{
    auto job = new KIO::OpenUrlJob(Settings::imageSaveLocation());
    job->setUiDelegate(KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled, this));
    job->start();
}

void ExportMenu::openPrintDialog()
{
    const auto target = menuTarget(this);
    if (!target) {
        return;
    }
    auto printer = new QPrinter(QPrinter::HighResolution);
    auto dialog = new QPrintDialog(printer);
    dialog->setAttribute(Qt::WA_DeleteOnClose);

    // properly set the transientparent chain
    setWidgetTransientParent(dialog, getWidgetTransientParent(this));

    connect(dialog, &QDialog::finished, dialog, [target = *target, printer](int result) {
        // The tab prints as it is when the dialog is accepted, and not at all once it is closed.
        const auto current = target.refresh ? target.refresh() : target;
        if (result == QDialog::Accepted && !current.image.isNull()) {
            ExportManager::instance()->doPrint(current, printer);
        }
        delete printer;
    });

    dialog->setVisible(true);
}

void ExportMenu::createOcrLanguageSubmenu()
{
    Q_ASSERT(!m_ocrLanguageMenu);

    auto ocrManager = OcrManager::instance();

    if (!ocrManager || !ocrManager->isAvailable()) {
        return;
    }

    m_ocrLanguageMenu = addMenu(i18nc("@action:menu", "Extract Text by Language"));
    m_ocrLanguageMenu->setIcon(QIcon::fromTheme(u"document-scan"_s));

    // Keep the submenu in sync with OCR status changes
    if (ocrManager) {
        connect(ocrManager, &OcrManager::statusChanged, this, &ExportMenu::buildOcrLanguageSubmenu);
    }

    if (auto settings = Settings::self()) {
        connect(settings, &Settings::ocrLanguagesChanged, this, &ExportMenu::buildOcrLanguageSubmenu);
    }

    connect(m_ocrLanguageMenu, &QMenu::aboutToShow, this, &ExportMenu::buildOcrLanguageSubmenu);

    buildOcrLanguageSubmenu();
}

void ExportMenu::buildOcrLanguageSubmenu()
{
    if (!m_ocrLanguageMenu) {
        return;
    }

    auto *menuAction = m_ocrLanguageMenu->menuAction();
    const auto setMenuEnabled = [this, menuAction](bool enabled) {
        m_ocrLanguageMenu->setEnabled(enabled);
        if (menuAction) {
            menuAction->setEnabled(enabled);
        }
    };

    m_ocrLanguageMenu->clear();

    auto ocrManager = OcrManager::instance();

    if (!ocrManager) {
        QAction *action = m_ocrLanguageMenu->addAction(i18n("OCR engine is not available."));
        action->setEnabled(false);
        setMenuEnabled(false);
        return;
    }

    const bool initializationFailed = ocrManager->status() == OcrManager::OcrStatus::Error;
    if (!ocrManager->isAvailable()) {
        QAction *action = m_ocrLanguageMenu->addAction(initializationFailed ? i18n("OCR is not available. Please install Tesseract OCR.")
                                                                            : i18n("OCR engine is initializing…"));
        action->setEnabled(false);
        setMenuEnabled(false);
        return;
    }

    const bool busy = ocrManager->status() == OcrManager::OcrStatus::Processing;
    const QMap<QString, QString> languages = ocrManager->availableLanguagesWithNames();

    if (languages.isEmpty()) {
        QAction *action = m_ocrLanguageMenu->addAction(i18n("No OCR language data available."));
        action->setEnabled(false);
        setMenuEnabled(false);
        return;
    }

    setMenuEnabled(!busy);

    for (auto it = languages.cbegin(); it != languages.cend(); ++it) {
        const QString &code = it.key();

        if (code == u"osd"_s) {
            continue;
        }

        QAction *languageAction = m_ocrLanguageMenu->addAction(it.value());
        languageAction->setEnabled(!busy);

        connect(languageAction, &QAction::triggered, this, [this, code]() {
            triggerExtraction(code);
        });
    }
}

void ExportMenu::triggerExtraction(const QString &languageCode)
{
    SpectacleCore::instance()->startOcrExtraction(languageCode);
}

#include "moc_ExportMenu.cpp"
