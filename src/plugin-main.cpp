#include <obs-module.h>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("stream-studio-obs", "ru-RU")

extern void register_vocalmaster_filter();

bool obs_module_load(void)
{
    blog(LOG_INFO, "[stream-studio-obs] Загрузка Vocal Studio v1.1.0...");
    register_vocalmaster_filter();
    blog(LOG_INFO, "[stream-studio-obs] Модуль Vocal Studio успешно зарегистрирован.");
    return true;
}

void obs_module_unload(void)
{
    blog(LOG_INFO, "[stream-studio-obs] Плагин выгружен.");
}
