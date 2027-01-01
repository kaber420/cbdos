#include "cbdos/language.hpp"
#include "cbdos/persistence.hpp"
#include <cstring>

namespace cbdos {
namespace lang {

namespace {

// Orden = orden de StrId (0x0000..0x003F). Misma forma que tendran los packs SD.
// ES sin acentos (estilo del codigo actual, evita tofu en montserrat 12/14/16).
static const char* const lang_es[] = {
    "Dashboard",                                   // 0x0000
    "", // 0x0001 DEPRECATED (reservado TLV)
    "", // 0x0002 DEPRECATED (reservado TLV)
    "", // 0x0003 DEPRECATED (reservado TLV)
    "", // 0x0004 DEPRECATED (reservado TLV)
    "", // 0x0005 DEPRECATED (reservado TLV)
    "", // 0x0006 DEPRECATED (reservado TLV)
    "", // 0x0007 DEPRECATED (reservado TLV)
    "", // 0x0008 DEPRECATED (reservado TLV)
    "", // 0x0009 DEPRECATED (reservado TLV)
    "", // 0x000A DEPRECATED (reservado TLV)
    "", // 0x000B DEPRECATED (reservado TLV)
    "", // 0x000C DEPRECATED (reservado TLV)
    "", // 0x000D DEPRECATED (reservado TLV)
    "", // 0x000E DEPRECATED (reservado TLV)
    "", // 0x000F DEPRECATED (reservado TLV)
    "", // 0x0010 DEPRECATED (reservado TLV)
    "", // 0x0011 DEPRECATED (reservado TLV)
    "Panel de Control",                            // 0x0012 CFG_TITLE
    "", // 0x0013 DEPRECATED (reservado TLV)
    "", // 0x0014 DEPRECATED (reservado TLV)
    "", // 0x0015 DEPRECATED (reservado TLV)
    "", // 0x0016 DEPRECATED (reservado TLV)
    "", // 0x0017 DEPRECATED (reservado TLV)
    "", // 0x0018 DEPRECATED (reservado TLV)
    "", // 0x0019 DEPRECATED (reservado TLV)
    "", // 0x001A DEPRECATED (reservado TLV)
    "", // 0x001B DEPRECATED (reservado TLV)
    "", // 0x001C DEPRECATED (reservado TLV)
    "", // 0x001D DEPRECATED (reservado TLV)
    "", // 0x001E DEPRECATED (reservado TLV)
    "", // 0x001F DEPRECATED (reservado TLV)
    "", // 0x0020 DEPRECATED (reservado TLV)
    "", // 0x0021 DEPRECATED (reservado TLV)
    "", // 0x0022 DEPRECATED (reservado TLV)
    "", // 0x0023 DEPRECATED (reservado TLV)
    "", // 0x0024 DEPRECATED (reservado TLV)
    "Modo USB",                                    // 0x0025
    "", // 0x0026 DEPRECATED (reservado TLV)
    "", // 0x0027 DEPRECATED (reservado TLV)
    "Modo HID seleccionado. Reiniciando...",       // 0x0028
    "Modo USB Host seleccionado. Reiniciando...",  // 0x0029
    "Idioma",                                      // 0x002A
    "", // 0x002B DEPRECATED (reservado TLV)
    "", // 0x002C DEPRECATED (reservado TLV)
    "Language: English. Rebooting...",             // 0x002D
    "Idioma: Espanol. Reiniciando...",             // 0x002E
    "CyBerDeck OS",                                // 0x002F
    "Version 0.2.8-alpha.1 (Universal Core)",          // 0x0030
    "Autor / Mantenedor",                          // 0x0031
    "Repositorio Oficial",                         // 0x0032
    "Sitio Web",                                   // 0x0033
    "Licencia de Software",                        // 0x0034
    "Enlace de la Licencia",                       // 0x0035
    "Hardware Target",                             // 0x0036
    "Cerrar",                                      // 0x0037
    "", // 0x0038 DEPRECATED (reservado TLV)
    "", // 0x0039 DEPRECATED (reservado TLV)
    "", // 0x003A DEPRECATED (reservado TLV)
    "", // 0x003B DEPRECATED (reservado TLV)
    "", // 0x003C DEPRECATED (reservado TLV)
    "", // 0x003D DEPRECATED (reservado TLV)
    "", // 0x003E DEPRECATED (reservado TLV)
    "", // 0x003F DEPRECATED (reservado TLV)
    "Espanol",                                     // 0x0040 (sin ñ: montserrat 12/14/16 no la trae)
    "English",                                     // 0x0041
    // WiFi 0x0042-0x004B
    "", // 0x0042 DEPRECATED (reservado TLV)
    "", // 0x0043 DEPRECATED (reservado TLV)
    "", // 0x0044 DEPRECATED (reservado TLV)
    "", // 0x0045 DEPRECATED (reservado TLV)
    "", // 0x0046 DEPRECATED (reservado TLV)
    "", // 0x0047 DEPRECATED (reservado TLV)
    "", // 0x0048 DEPRECATED (reservado TLV)
    "", // 0x0049 DEPRECATED (reservado TLV)
    "", // 0x004A DEPRECATED (reservado TLV)
    "", // 0x004B DEPRECATED (reservado TLV)
    // Storage 0x004C-0x0065
    "", // 0x004C DEPRECATED (reservado TLV)
    "", // 0x004D DEPRECATED (reservado TLV)
    "", // 0x004E DEPRECATED (reservado TLV)
    "", // 0x004F DEPRECATED (reservado TLV)
    "", // 0x0050 DEPRECATED (reservado TLV)
    "", // 0x0051 DEPRECATED (reservado TLV)
    "", // 0x0052 DEPRECATED (reservado TLV)
    "", // 0x0053 DEPRECATED (reservado TLV)
    "", // 0x0054 DEPRECATED (reservado TLV)
    "", // 0x0055 DEPRECATED (reservado TLV)
    "", // 0x0056 DEPRECATED (reservado TLV)
    "", // 0x0057 DEPRECATED (reservado TLV)
    "", // 0x0058 DEPRECATED (reservado TLV)
    "", // 0x0059 DEPRECATED (reservado TLV)
    "", // 0x005A DEPRECATED (reservado TLV)
    "", // 0x005B DEPRECATED (reservado TLV)
    "", // 0x005C DEPRECATED (reservado TLV)
    "", // 0x005D DEPRECATED (reservado TLV)
    "", // 0x005E DEPRECATED (reservado TLV)
    "", // 0x005F DEPRECATED (reservado TLV)
    "", // 0x0060 DEPRECATED (reservado TLV)
    "", // 0x0061 DEPRECATED (reservado TLV)
    "", // 0x0062 DEPRECATED (reservado TLV)
    "", // 0x0063 DEPRECATED (reservado TLV)
    "", // 0x0064 DEPRECATED (reservado TLV)
    "", // 0x0065 DEPRECATED (reservado TLV)
    // NetworkManager 0x0066-0x0080
    "", // 0x0066 DEPRECATED (reservado TLV)
    "", // 0x0067 DEPRECATED (reservado TLV)
    "", // 0x0068 DEPRECATED (reservado TLV)
    "", // 0x0069 DEPRECATED (reservado TLV)
    "", // 0x006A DEPRECATED (reservado TLV)
    "", // 0x006B DEPRECATED (reservado TLV)
    "", // 0x006C DEPRECATED (reservado TLV)
    "", // 0x006D DEPRECATED (reservado TLV)
    "", // 0x006E DEPRECATED (reservado TLV)
    "", // 0x006F DEPRECATED (reservado TLV)
    "", // 0x0070 DEPRECATED (reservado TLV)
    "", // 0x0071 DEPRECATED (reservado TLV)
    "", // 0x0072 DEPRECATED (reservado TLV)
    "", // 0x0073 DEPRECATED (reservado TLV)
    "", // 0x0074 DEPRECATED (reservado TLV)
    "", // 0x0075 DEPRECATED (reservado TLV)
    "", // 0x0076 DEPRECATED (reservado TLV)
    "", // 0x0077 DEPRECATED (reservado TLV)
    "", // 0x0078 DEPRECATED (reservado TLV)
    "", // 0x0079 DEPRECATED (reservado TLV)
    "", // 0x007A DEPRECATED (reservado TLV)
    "", // 0x007B DEPRECATED (reservado TLV)
    "", // 0x007C DEPRECATED (reservado TLV)
    "", // 0x007D DEPRECATED (reservado TLV)
    "", // 0x007E DEPRECATED (reservado TLV)
    "", // 0x007F DEPRECATED (reservado TLV)
    "", // 0x0080 DEPRECATED (reservado TLV)
    // PowerConfig 0x0081-0x008E
    "", // 0x0081 DEPRECATED (reservado TLV)
    "", // 0x0082 DEPRECATED (reservado TLV)
    "", // 0x0083 DEPRECATED (reservado TLV)
    "", // 0x0084 DEPRECATED (reservado TLV)
    "", // 0x0085 DEPRECATED (reservado TLV)
    "", // 0x0086 DEPRECATED (reservado TLV)
    "", // 0x0087 DEPRECATED (reservado TLV)
    "", // 0x0088 DEPRECATED (reservado TLV)
    "", // 0x0089 DEPRECATED (reservado TLV)
    "", // 0x008A DEPRECATED (reservado TLV)
    "", // 0x008B DEPRECATED (reservado TLV)
    "", // 0x008C DEPRECATED (reservado TLV)
    "", // 0x008D DEPRECATED (reservado TLV)
    "", // 0x008E DEPRECATED (reservado TLV)
    // TimeConfig 0x008F-0x009A
    "", // 0x008F DEPRECATED (reservado TLV)
    "", // 0x0090 DEPRECATED (reservado TLV)
    "", // 0x0091 DEPRECATED (reservado TLV)
    "", // 0x0092 DEPRECATED (reservado TLV)
    "", // 0x0093 DEPRECATED (reservado TLV)
    "", // 0x0094 DEPRECATED (reservado TLV)
    "", // 0x0095 DEPRECATED (reservado TLV)
    "", // 0x0096 DEPRECATED (reservado TLV)
    "", // 0x0097 DEPRECATED (reservado TLV)
    "", // 0x0098 DEPRECATED (reservado TLV)
    "", // 0x0099 DEPRECATED (reservado TLV)
    "", // 0x009A DEPRECATED (reservado TLV)
    // FileManager 0x009B-0x00A5 (DEPRECATED: migrado a files/)
    "", // 0x009B DEPRECATED (reservado TLV)
    "", // 0x009C DEPRECATED (reservado TLV)
    "", // 0x009D DEPRECATED (reservado TLV)
    "", // 0x009E DEPRECATED (reservado TLV)
    "", // 0x009F DEPRECATED (reservado TLV)
    "", // 0x00A0 DEPRECATED (reservado TLV)
    "", // 0x00A1 DEPRECATED (reservado TLV)
    "", // 0x00A2 DEPRECATED (reservado TLV)
    "", // 0x00A3 DEPRECATED (reservado TLV)
    "", // 0x00A4 DEPRECATED (reservado TLV)
    "", // 0x00A5 DEPRECATED (reservado TLV)
    // TextEditor 0x00A6-0x00AC (DEPRECATED: migrado a editor/)
    "", // 0x00A6 DEPRECATED (reservado TLV)
    "", // 0x00A7 DEPRECATED (reservado TLV)
    "", // 0x00A8 DEPRECATED (reservado TLV)
    "", // 0x00A9 DEPRECATED (reservado TLV)
    "", // 0x00AA DEPRECATED (reservado TLV)
    "", // 0x00AB DEPRECATED (reservado TLV)
    "", // 0x00AC DEPRECATED (reservado TLV)
    // Lote 1
    "", // 0x00AD DEPRECATED (reservado TLV)
    "", // 0x00AE DEPRECATED (reservado TLV)
    "", // 0x00AF DEPRECATED (reservado TLV)
    "", // 0x00B0 DEPRECATED (reservado TLV)
    "", // 0x00B1 DEPRECATED (reservado TLV)
    "", // 0x00B2 DEPRECATED (reservado TLV)
    "", // 0x00B3 DEPRECATED (reservado TLV)
    "", // 0x00B4 DEPRECATED (reservado TLV)
    "", // 0x00B5 DEPRECATED (reservado TLV)
    "", // 0x00B6 DEPRECATED (reservado TLV)
    "", // 0x00B7 DEPRECATED (reservado TLV)
    "", // 0x00B8 DEPRECATED (reservado TLV)
    "", // 0x00B9 DEPRECATED (reservado TLV)
    "", // 0x00BA DEPRECATED (reservado TLV)
    "", // 0x00BB DEPRECATED (reservado TLV)
    "", // 0x00BC DEPRECATED (reservado TLV)
    "", // 0x00BD DEPRECATED (reservado TLV)
    "", // 0x00BE DEPRECATED (reservado TLV)
    "", // 0x00BF DEPRECATED (reservado TLV)
    "", // 0x00C0 DEPRECATED (reservado TLV)
    "", // 0x00C1 DEPRECATED (reservado TLV)
    "", // 0x00C2 DEPRECATED (reservado TLV)
    "Teclado / Raton (HID)",                       // 0x00C3
    "Llave FIDO2 (Kerberos)",                      // 0x00C4
    "USB Host (Modem/CDC)",                        // 0x00C5
    "", // 0x00C6 DEPRECATED (reservado TLV)
    "Modo FIDO2 seleccionado. Reiniciando...",     // 0x00C7
    "Consola Serie / CDC",                         // 0x00C8
    "", // 0x00C9 DEPRECATED (reservado TLV)
    "Modo Consola CDC seleccionado. Reiniciando...", // 0x00CA
    "", // 0x00CB DEPRECATED (reservado TLV)
    "", // 0x00CC DEPRECATED (reservado TLV)
    "", // 0x00CD DEPRECATED (reservado TLV)
    "", // 0x00CE DEPRECATED (reservado TLV)
    "", // 0x00CF DEPRECATED (reservado TLV)
    "Ingresar PIN",                                // 0x00D0
    "PIN Incorrecto",                              // 0x00D1
    "Acceso Concedido",                            // 0x00D2
    "Dispositivo Bloqueado",                       // 0x00D3
    "", // 0x00D4 DEPRECATED (reservado TLV)
    "", // 0x00D5 DEPRECATED (reservado TLV)
    "", // 0x00D6 DEPRECATED (reservado TLV)
    "", // 0x00D7 DEPRECATED (reservado TLV)
    "", // 0x00D8 DEPRECATED (reservado TLV)
    "", // 0x00D9 DEPRECATED (reservado TLV)
    "", // 0x00DA DEPRECATED (reservado TLV)
    "", // 0x00DB DEPRECATED (reservado TLV)
    "", // 0x00DC DEPRECATED (reservado TLV)
    "", // 0x00DD DEPRECATED (reservado TLV)
    "", // 0x00DE DEPRECATED (reservado TLV)
    "", // 0x00DF DEPRECATED (reservado TLV)
    "", // 0x00E0 DEPRECATED (reservado TLV)
    "", // 0x00E1 DEPRECATED (reservado TLV)
    "", // 0x00E2 DEPRECATED (reservado TLV)
    "", // 0x00E3 DEPRECATED (reservado TLV)
    "", // 0x00E4 DEPRECATED (reservado TLV)
    "", // 0x00E5 DEPRECATED (reservado TLV)
};

static const char* const lang_en[] = {
    "Dashboard",
    "", // 0x0001 DEPRECATED (reservado TLV)
    "", // 0x0002 DEPRECATED (reservado TLV)
    "", // 0x0003 DEPRECATED (reservado TLV)
    "", // 0x0004 DEPRECATED (reservado TLV)
    "", // 0x0005 DEPRECATED (reservado TLV)
    "", // 0x0006 DEPRECATED (reservado TLV)
    "", // 0x0007 DEPRECATED (reservado TLV)
    "", // 0x0008 DEPRECATED (reservado TLV)
    "", // 0x0009 DEPRECATED (reservado TLV)
    "", // 0x000A DEPRECATED (reservado TLV)
    "", // 0x000B DEPRECATED (reservado TLV)
    "", // 0x000C DEPRECATED (reservado TLV)
    "", // 0x000D DEPRECATED (reservado TLV)
    "", // 0x000E DEPRECATED (reservado TLV)
    "", // 0x000F DEPRECATED (reservado TLV)
    "", // 0x0010 DEPRECATED (reservado TLV)
    "", // 0x0011 DEPRECATED (reservado TLV)
    "Control Panel",
    "", // 0x0013 DEPRECATED (reservado TLV)
    "", // 0x0014 DEPRECATED (reservado TLV)
    "", // 0x0015 DEPRECATED (reservado TLV)
    "", // 0x0016 DEPRECATED (reservado TLV)
    "", // 0x0017 DEPRECATED (reservado TLV)
    "", // 0x0018 DEPRECATED (reservado TLV)
    "", // 0x0019 DEPRECATED (reservado TLV)
    "", // 0x001A DEPRECATED (reservado TLV)
    "", // 0x001B DEPRECATED (reservado TLV)
    "", // 0x001C DEPRECATED (reservado TLV)
    "", // 0x001D DEPRECATED (reservado TLV)
    "", // 0x001E DEPRECATED (reservado TLV)
    "", // 0x001F DEPRECATED (reservado TLV)
    "", // 0x0020 DEPRECATED (reservado TLV)
    "", // 0x0021 DEPRECATED (reservado TLV)
    "", // 0x0022 DEPRECATED (reservado TLV)
    "", // 0x0023 DEPRECATED (reservado TLV)
    "", // 0x0024 DEPRECATED (reservado TLV)
    "USB Mode",
    "", // 0x0026 DEPRECATED (reservado TLV)
    "", // 0x0027 DEPRECATED (reservado TLV)
    "HID Mode selected. Rebooting...",
    "USB Host Mode selected. Rebooting...",
    "Language",
    "", // 0x002B DEPRECATED (reservado TLV)
    "", // 0x002C DEPRECATED (reservado TLV)
    "Language: English. Rebooting...",
    "Idioma: Espanol. Reiniciando...",
    "CyBerDeck OS",
    "Version 0.2.8-alpha.1 (Universal Core)",
    "Author / Maintainer",
    "Official Repository",
    "Website",
    "Software License",
    "License Link",
    "Hardware Target",
    "Close",
    "", // 0x0038 DEPRECATED (reservado TLV)
    "", // 0x0039 DEPRECATED (reservado TLV)
    "", // 0x003A DEPRECATED (reservado TLV)
    "", // 0x003B DEPRECATED (reservado TLV)
    "", // 0x003C DEPRECATED (reservado TLV)
    "", // 0x003D DEPRECATED (reservado TLV)
    "", // 0x003E DEPRECATED (reservado TLV)
    "", // 0x003F DEPRECATED (reservado TLV)
    "Espanol",
    "English",
    // WiFi 0x0042-0x004B
    "", // 0x0042 DEPRECATED (reservado TLV)
    "", // 0x0043 DEPRECATED (reservado TLV)
    "", // 0x0044 DEPRECATED (reservado TLV)
    "", // 0x0045 DEPRECATED (reservado TLV)
    "", // 0x0046 DEPRECATED (reservado TLV)
    "", // 0x0047 DEPRECATED (reservado TLV)
    "", // 0x0048 DEPRECATED (reservado TLV)
    "", // 0x0049 DEPRECATED (reservado TLV)
    "", // 0x004A DEPRECATED (reservado TLV)
    "", // 0x004B DEPRECATED (reservado TLV)
    // Storage 0x004C-0x0065
    "", // 0x004C DEPRECATED (reservado TLV)
    "", // 0x004D DEPRECATED (reservado TLV)
    "", // 0x004E DEPRECATED (reservado TLV)
    "", // 0x004F DEPRECATED (reservado TLV)
    "", // 0x0050 DEPRECATED (reservado TLV)
    "", // 0x0051 DEPRECATED (reservado TLV)
    "", // 0x0052 DEPRECATED (reservado TLV)
    "", // 0x0053 DEPRECATED (reservado TLV)
    "", // 0x0054 DEPRECATED (reservado TLV)
    "", // 0x0055 DEPRECATED (reservado TLV)
    "", // 0x0056 DEPRECATED (reservado TLV)
    "", // 0x0057 DEPRECATED (reservado TLV)
    "", // 0x0058 DEPRECATED (reservado TLV)
    "", // 0x0059 DEPRECATED (reservado TLV)
    "", // 0x005A DEPRECATED (reservado TLV)
    "", // 0x005B DEPRECATED (reservado TLV)
    "", // 0x005C DEPRECATED (reservado TLV)
    "", // 0x005D DEPRECATED (reservado TLV)
    "", // 0x005E DEPRECATED (reservado TLV)
    "", // 0x005F DEPRECATED (reservado TLV)
    "", // 0x0060 DEPRECATED (reservado TLV)
    "", // 0x0061 DEPRECATED (reservado TLV)
    "", // 0x0062 DEPRECATED (reservado TLV)
    "", // 0x0063 DEPRECATED (reservado TLV)
    "", // 0x0064 DEPRECATED (reservado TLV)
    "", // 0x0065 DEPRECATED (reservado TLV)
    // NetworkManager 0x0066-0x0080
    "", // 0x0066 DEPRECATED (reservado TLV)
    "", // 0x0067 DEPRECATED (reservado TLV)
    "", // 0x0068 DEPRECATED (reservado TLV)
    "", // 0x0069 DEPRECATED (reservado TLV)
    "", // 0x006A DEPRECATED (reservado TLV)
    "", // 0x006B DEPRECATED (reservado TLV)
    "", // 0x006C DEPRECATED (reservado TLV)
    "", // 0x006D DEPRECATED (reservado TLV)
    "", // 0x006E DEPRECATED (reservado TLV)
    "", // 0x006F DEPRECATED (reservado TLV)
    "", // 0x0070 DEPRECATED (reservado TLV)
    "", // 0x0071 DEPRECATED (reservado TLV)
    "", // 0x0072 DEPRECATED (reservado TLV)
    "", // 0x0073 DEPRECATED (reservado TLV)
    "", // 0x0074 DEPRECATED (reservado TLV)
    "", // 0x0075 DEPRECATED (reservado TLV)
    "", // 0x0076 DEPRECATED (reservado TLV)
    "", // 0x0077 DEPRECATED (reservado TLV)
    "", // 0x0078 DEPRECATED (reservado TLV)
    "", // 0x0079 DEPRECATED (reservado TLV)
    "", // 0x007A DEPRECATED (reservado TLV)
    "", // 0x007B DEPRECATED (reservado TLV)
    "", // 0x007C DEPRECATED (reservado TLV)
    "", // 0x007D DEPRECATED (reservado TLV)
    "", // 0x007E DEPRECATED (reservado TLV)
    "", // 0x007F DEPRECATED (reservado TLV)
    "", // 0x0080 DEPRECATED (reservado TLV)
    // PowerConfig 0x0081-0x008E
    "", // 0x0081 DEPRECATED (reservado TLV)
    "", // 0x0082 DEPRECATED (reservado TLV)
    "", // 0x0083 DEPRECATED (reservado TLV)
    "", // 0x0084 DEPRECATED (reservado TLV)
    "", // 0x0085 DEPRECATED (reservado TLV)
    "", // 0x0086 DEPRECATED (reservado TLV)
    "", // 0x0087 DEPRECATED (reservado TLV)
    "", // 0x0088 DEPRECATED (reservado TLV)
    "", // 0x0089 DEPRECATED (reservado TLV)
    "", // 0x008A DEPRECATED (reservado TLV)
    "", // 0x008B DEPRECATED (reservado TLV)
    "", // 0x008C DEPRECATED (reservado TLV)
    "", // 0x008D DEPRECATED (reservado TLV)
    "", // 0x008E DEPRECATED (reservado TLV)
    // TimeConfig 0x008F-0x009A
    "", // 0x008F DEPRECATED (reservado TLV)
    "", // 0x0090 DEPRECATED (reservado TLV)
    "", // 0x0091 DEPRECATED (reservado TLV)
    "", // 0x0092 DEPRECATED (reservado TLV)
    "", // 0x0093 DEPRECATED (reservado TLV)
    "", // 0x0094 DEPRECATED (reservado TLV)
    "", // 0x0095 DEPRECATED (reservado TLV)
    "", // 0x0096 DEPRECATED (reservado TLV)
    "", // 0x0097 DEPRECATED (reservado TLV)
    "", // 0x0098 DEPRECATED (reservado TLV)
    "", // 0x0099 DEPRECATED (reservado TLV)
    "", // 0x009A DEPRECATED (reservado TLV)
    // FileManager 0x009B-0x00A5 (DEPRECATED: migrado a files/)
    "", // 0x009B DEPRECATED (reservado TLV)
    "", // 0x009C DEPRECATED (reservado TLV)
    "", // 0x009D DEPRECATED (reservado TLV)
    "", // 0x009E DEPRECATED (reservado TLV)
    "", // 0x009F DEPRECATED (reservado TLV)
    "", // 0x00A0 DEPRECATED (reservado TLV)
    "", // 0x00A1 DEPRECATED (reservado TLV)
    "", // 0x00A2 DEPRECATED (reservado TLV)
    "", // 0x00A3 DEPRECATED (reservado TLV)
    "", // 0x00A4 DEPRECATED (reservado TLV)
    "", // 0x00A5 DEPRECATED (reservado TLV)
    // TextEditor 0x00A6-0x00AC (DEPRECATED: migrado a editor/)
    "", // 0x00A6 DEPRECATED (reservado TLV)
    "", // 0x00A7 DEPRECATED (reservado TLV)
    "", // 0x00A8 DEPRECATED (reservado TLV)
    "", // 0x00A9 DEPRECATED (reservado TLV)
    "", // 0x00AA DEPRECATED (reservado TLV)
    "", // 0x00AB DEPRECATED (reservado TLV)
    "", // 0x00AC DEPRECATED (reservado TLV)
    // Lote 1
    "", // 0x00AD DEPRECATED (reservado TLV)
    "", // 0x00AE DEPRECATED (reservado TLV)
    "", // 0x00AF DEPRECATED (reservado TLV)
    "", // 0x00B0 DEPRECATED (reservado TLV)
    "", // 0x00B1 DEPRECATED (reservado TLV)
    "", // 0x00B2 DEPRECATED (reservado TLV)
    "", // 0x00B3 DEPRECATED (reservado TLV)
    "", // 0x00B4 DEPRECATED (reservado TLV)
    "", // 0x00B5 DEPRECATED (reservado TLV)
    "", // 0x00B6 DEPRECATED (reservado TLV)
    "", // 0x00B7 DEPRECATED (reservado TLV)
    "", // 0x00B8 DEPRECATED (reservado TLV)
    "", // 0x00B9 DEPRECATED (reservado TLV)
    "", // 0x00BA DEPRECATED (reservado TLV)
    "", // 0x00BB DEPRECATED (reservado TLV)
    "", // 0x00BC DEPRECATED (reservado TLV)
    "", // 0x00BD DEPRECATED (reservado TLV)
    "", // 0x00BE DEPRECATED (reservado TLV)
    "", // 0x00BF DEPRECATED (reservado TLV)
    "", // 0x00C0 DEPRECATED (reservado TLV)
    "", // 0x00C1 DEPRECATED (reservado TLV)
    "", // 0x00C2 DEPRECATED (reservado TLV)
    "Keyboard / Mouse (HID)",                      // 0x00C3
    "FIDO2 Key (Kerberos)",                        // 0x00C4
    "USB Host (Modem/CDC)",                        // 0x00C5
    "", // 0x00C6 DEPRECATED (reservado TLV)
    "FIDO2 Mode selected. Rebooting...",           // 0x00C7
    "Serial Console / CDC",                        // 0x00C8
    "", // 0x00C9 DEPRECATED (reservado TLV)
    "CDC Console Mode selected. Rebooting...",     // 0x00CA
    "", // 0x00CB DEPRECATED (reservado TLV)
    "", // 0x00CC DEPRECATED (reservado TLV)
    "", // 0x00CD DEPRECATED (reservado TLV)
    "", // 0x00CE DEPRECATED (reservado TLV)
    "", // 0x00CF DEPRECATED (reservado TLV)
    "Enter PIN",                                   // 0x00D0
    "Incorrect PIN",                               // 0x00D1
    "Access Granted",                              // 0x00D2
    "Device Locked",                               // 0x00D3
    "", // 0x00D4 DEPRECATED (reservado TLV)
    "", // 0x00D5 DEPRECATED (reservado TLV)
    "", // 0x00D6 DEPRECATED (reservado TLV)
    "", // 0x00D7 DEPRECATED (reservado TLV)
    "", // 0x00D8 DEPRECATED (reservado TLV)
    "", // 0x00D9 DEPRECATED (reservado TLV)
    "", // 0x00DA DEPRECATED (reservado TLV)
    "", // 0x00DB DEPRECATED (reservado TLV)
    "", // 0x00DC DEPRECATED (reservado TLV)
    "", // 0x00DD DEPRECATED (reservado TLV)
    "", // 0x00DE DEPRECATED (reservado TLV)
    "", // 0x00DF DEPRECATED (reservado TLV)
    "", // 0x00E0 DEPRECATED (reservado TLV)
    "", // 0x00E1 DEPRECATED (reservado TLV)
    "", // 0x00E2 DEPRECATED (reservado TLV)
    "", // 0x00E3 DEPRECATED (reservado TLV)
    "", // 0x00E4 DEPRECATED (reservado TLV)
    "", // 0x00E5 DEPRECATED (reservado TLV)
};

static_assert(sizeof(lang_es) / sizeof(lang_es[0]) == (size_t)StrId::STR_COUNT,
              "lang_es fuera de sync con StrId");
static_assert(sizeof(lang_en) / sizeof(lang_en[0]) == (size_t)StrId::STR_COUNT,
              "lang_en fuera de sync con StrId");

static Lang s_lang = Lang::ES;

}  // namespace

const char* tr(StrId id) {
    uint16_t i = (uint16_t)id;
    if (i >= (uint16_t)StrId::STR_COUNT) return "?";
    const char* s = (s_lang == Lang::EN) ? lang_en[i] : lang_es[i];
    if (!s || !*s) s = lang_es[i];  // fallback ES
    return s ? s : "?";
}

Lang getLanguage() { return s_lang; }

const char* getLanguageCode() { return (s_lang == Lang::EN) ? "en" : "es"; }

void setLanguage(Lang lang) {
    s_lang = lang;
    auto* backend = persistence::getBackend();
    if (backend && backend->begin("cbdos_sys", false)) {
        backend->setString("lang", (lang == Lang::EN) ? "en" : "es");
        backend->end();
    }
}

void setLanguageByCode(const char* code) {
    if (code && (std::strcmp(code, "en") == 0 || std::strcmp(code, "EN") == 0)) {
        setLanguage(Lang::EN);
    } else {
        setLanguage(Lang::ES);
    }
}

void initLanguage() {
    auto* backend = persistence::getBackend();
    if (!backend || !backend->begin("cbdos_sys", true)) return;
    std::string code = backend->getString("lang", "es");
    backend->end();
    s_lang = (code == "en" || code == "EN") ? Lang::EN : Lang::ES;
}

bool loadSdPack(const char* path) {
    (void)path;
    return false;  // Fase 2: packs /sdcard/lang/*.tlv. Fallback a Flash.
}

}  // namespace lang
}  // namespace cbdos
