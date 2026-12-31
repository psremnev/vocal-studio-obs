#pragma once

#include <obs-module.h>
#include <obs-frontend-api.h>
#include <QMainWindow>
#include <QDialog>
#include <QListWidget>
#include <QMetaObject>
#include <QTimer>

// Функция для кнопки "Настроить горячие клавиши" внутри плагина
inline void OpenOBSHotkeysSettings()
{
    QMainWindow *mainWindow = static_cast<QMainWindow *>(obs_frontend_get_main_window());
    if (!mainWindow)
        return;

    // Вызываем стандартное открытие окна настроек OBS
    QMetaObject::invokeMethod(mainWindow, "on_action_Settings_triggered", Qt::QueuedConnection);

    // Через небольшую задержку переключаем активную вкладку на "Горячие клавиши"
    QTimer::singleShot(150, [mainWindow]() {
        for (QWidget *w : mainWindow->findChildren<QWidget *>()) {
            if (w->objectName() == "OBSBasicSettings") {
                QListWidget *list = w->findChild<QListWidget *>("listWidget");
                if (list) {
                    for (int i = 0; i < list->count(); ++i) {
                        QString text = list->item(i)->text();
                        if (text.contains("Горячие", Qt::CaseInsensitive) ||
                            text.contains("Hotkey", Qt::CaseInsensitive)) {
                            list->setCurrentRow(i);
                            break;
                        }
                    }
                }
                break;
            }
        }
    });
}
