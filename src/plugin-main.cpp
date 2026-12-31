#include <obs-module.h>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("vocal-studio-obs", "ru-RU")

extern void register_vocalmaster_filter();

bool obs_module_load(void)
{
    blog(LOG_INFO, "[vocal-studio-obs] Загрузка Vocal Studio v1.0.0...");
    register_vocalmaster_filter();
    blog(LOG_INFO, "[vocal-studio-obs] Фильтр Vocal Studio успешно зарегистрирован.");
    return true;
}

void obs_module_unload(void)
{
    blog(LOG_INFO, "[vocal-studio-obs] Плагин выгружен.");
}
