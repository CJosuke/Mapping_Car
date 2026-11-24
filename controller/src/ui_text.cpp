#include "ui_text.h"

namespace
{
    constexpr uint8_t kLanguageCount = 3;
    constexpr uint8_t kTextCount = static_cast<uint8_t>(TextKey::HoldMenu) + 1;

    const char *const kTable[kLanguageCount][kTextCount] = {
        {
            "Motion",
            "Autonomous",
            "Sounds",
            "Map",
            "Help",
            "Back",
            "Play",
            "Character",
            "Difficulty",
            "Exit",
            "Start session",
            "Distance",
            "Target",
            "Stop",
            "Stopping...",
            "Dino run",
            "Dino help",
            "Top score",
            "Total deaths",
            "left/right changes",
            "Status",
            "Connect",
            "Disconnect",
            "Stepper: ON",
            "Stepper: OFF",
            "Telemetry: ON",
            "Telemetry: OFF",
            "Robot not connected",
            "Starting...",
            "Language",
            "Brightness",
            "Saturation",
            "Joystick calibration",
            "Gyro tracker",
            "Orientation lock",
            "ON",
            "OFF",
            "Settings",
            "Unavailable",
            "English",
            "Spanish",
            "Kiswahili",
            "GAME OVER",
            "Score",
            "New best!",
            "Best",
            "Press: retry",
            "Hold: menu",
        },
        {
            "Movimiento",
            "Autonomo",
            "Sonidos",
            "Mapa",
            "Ayuda",
            "Atras",
            "Jugar",
            "Personaje",
            "Dificultad",
            "Salir",
            "Iniciar sesion",
            "Distancia",
            "Objetivo",
            "Detener",
            "Deteniendo...",
            "Dino",
            "Ayuda dino",
            "Mejor puntaje",
            "Muertes totales",
            "izq/der cambia",
            "Estado",
            "Conectar",
            "Desconectar",
            "Stepper: ON",
            "Stepper: OFF",
            "Telemetria: ON",
            "Telemetria: OFF",
            "Robot no conectado",
            "Iniciando...",
            "Idioma",
            "Brillo",
            "Saturacion",
            "Calibracion joystick",
            "Tracker giro",
            "Bloqueo orientacion",
            "ON",
            "OFF",
            "Ajustes",
            "No disponible",
            "Ingles",
            "Espanol",
            "Kiswahili",
            "FIN DEL JUEGO",
            "Puntaje",
            "Nuevo record!",
            "Mejor",
            "Pulsa: reintento",
            "Mantener: menu",
        },
        {
            "Mwendo",
            "Otomatiki",
            "Sauti",
            "Ramani",
            "Msaada",
            "Rudi",
            "Anza",
            "Mhusika",
            "Ugumu",
            "Toka",
            "Anza safari",
            "Umbali",
            "Lengo",
            "Simamisha",
            "Inasimamisha...",
            "Dino",
            "Msaada wa dino",
            "Alama bora",
            "Vifo vyote",
            "kushoto/kulia badilisha",
            "Hali",
            "Unganisha",
            "Tenganisha",
            "Stepper: ON",
            "Stepper: OFF",
            "Telemetria: ON",
            "Telemetria: OFF",
            "Roboti haijaunganishwa",
            "Inaanza...",
            "Lugha",
            "Mwangaza",
            "Saturisheni",
            "Kalibresheni ya joystick",
            "Kifuatiliaji gyro",
            "Kufunga mwelekeo",
            "ON",
            "OFF",
            "Mipangilio",
            "Haipatikani",
            "Kiingereza",
            "Kihispania",
            "Kiswahili",
            "MCHEZO UMEISHA",
            "Alama",
            "Bora mpya!",
            "Bora",
            "Bonyeza: rudia",
            "Shikilia: menyu",
        }};

    uint8_t languageIndex(AppLanguage language)
    {
        const uint8_t value = static_cast<uint8_t>(language);
        return (value < kLanguageCount) ? value : 0;
    }
}

const char *tr(TextKey key, AppLanguage language)
{
    return kTable[languageIndex(language)][static_cast<uint8_t>(key)];
}

const char *languageDisplayName(AppLanguage value, AppLanguage displayLanguage)
{
    switch (value)
    {
    case AppLanguage::English:
        return tr(TextKey::English, displayLanguage);
    case AppLanguage::Spanish:
        return tr(TextKey::Spanish, displayLanguage);
    default:
        return tr(TextKey::Kiswahili, displayLanguage);
    }
}
