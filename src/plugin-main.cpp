#include <obs-module.h>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("stream-studio-obs", "ru-RU")

extern void register_vocalmaster_filter();
extern void register_cammaster_filter();

bool obs_module_load(void)
{
    blog(LOG_INFO, "[stream-studio-obs] Загрузка плагина v1.0.0...");

    register_vocalmaster_filter();
    register_cammaster_filter();

    blog(LOG_INFO, "[stream-studio-obs] Модули VocalMaster Pro (Звук) и CamMaster Pro (Камера) успешно зарегистрированы.");
    return true;
}

void obs_module_unload(void)
{
    blog(LOG_INFO, "[stream-studio-obs] Плагин выгружен.");
}
