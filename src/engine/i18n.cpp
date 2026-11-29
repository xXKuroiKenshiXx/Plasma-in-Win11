#include "i18n.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cwchar>

namespace pw {

namespace {

struct Entry {
    const wchar_t *en;
    const wchar_t *es;
};

// UI strings and whole log lines.
const Entry kStrings[] = {
    // control panel
    {L"Plasma for Windows", L"Plasma para Windows"},
    {L"Status", L"Estado"},
    {L"Plasma install", L"Instalación de Plasma"},
    {L"Browse...", L"Examinar..."},
    {L"Install...", L"Instalar..."},
    {L"Plasma session", L"Sesión de Plasma"},
    {L"Start Plasma", L"Iniciar Plasma"},
    {L"Stop Plasma", L"Detener Plasma"},
    {L"Test without Explorer", L"Probar sin Explorer"},
    {L"Explorer returns after (min):", L"Explorer vuelve tras (min):"},
    {L"Explorer returns after", L"Explorer vuelve en"},
    {L"Mute music", L"Silenciar música"},
    {L"Play music", L"Activar música"},
    {L"End test", L"Terminar prueba"},
    {L"Import Windows taskbar pins", L"Importar fijados de Windows"},
    {L"Windows Explorer", L"Explorador de Windows"},
    {L"Close Explorer", L"Cerrar Explorer"},
    {L"Start Explorer", L"Iniciar Explorer"},
    {L"Restart Explorer", L"Reiniciar Explorer"},
    {L"Shell at sign-in (this user only)", L"Shell al iniciar sesión (solo este usuario)"},
    {L"Use Plasma as shell", L"Usar Plasma como shell"},
    {L"Back to Explorer", L"Volver a Explorer"},
    {L"Back up setting", L"Copiar ajuste"},
    {L"Restore backup", L"Restaurar copia"},
    {L"Log", L"Registro"},
    {L"Open logs folder", L"Abrir carpeta de registros"},
    {L"yes", L"sí"},
    {L"no", L"no"},
    {L"active", L"activo"},
    {L"off", L"desactivado"},
    {L"none", L"ninguna"},
    {L"(not found)", L"(no encontrada)"},
    {L"no - use Browse or Install", L"no - usa Examinar o Instalar"},
    {L"Windows default (Explorer)", L"predeterminado de Windows (Explorer)"},
    {L"Windows:            ", L"Windows:            "},
    {L"Plasma installed:   ", L"Plasma instalado:   "},
    {L"Plasma running:     ", L"Plasma en marcha:   "},
    {L"Explorer running:   ", L"Explorer en marcha: "},
    {L"Test mode:          ", L"Modo de prueba:     "},
    {L"Your shell:         ", L"Tu shell:           "},
    {L"Shell backup:       ", L"Copia del shell:    "},
    {L"Select the Plasma folder (the one that contains bin\\plasmashell.exe)",
     L"Elige la carpeta de Plasma (la que contiene bin\\plasmashell.exe)"},
    {L"That folder does not contain bin\\plasmashell.exe.", L"Esa carpeta no contiene bin\\plasmashell.exe."},
    {L"Close Explorer (taskbar and Start menu)?\n\nBring it back with \"Start Explorer\" here, or Ctrl+Shift+Esc > Run new task > explorer.exe.",
     L"¿Cerrar Explorer (barra de tareas y menú Inicio)?\n\nPuedes recuperarlo con \"Iniciar Explorer\" aquí, o con Ctrl+Mayús+Esc > Ejecutar nueva tarea > explorer.exe."},
    {L"Start the test: Plasma ON, Explorer OFF.\n\nThis does not change your shell setting; signing out also brings Explorer back. Continue?",
     L"Iniciar la prueba: Plasma encendido, Explorer apagado.\n\nNo cambia tu ajuste de shell; cerrar sesión también recupera Explorer. ¿Continuar?"},
    {L"Make Plasma your shell for this Windows user?\n\nIt takes effect at your next sign-in. If Plasma keeps crashing, Explorer is started "
     L"automatically. To undo: run this program and choose \"Back to Explorer\" (Ctrl+Shift+Esc > Run new task opens it).",
     L"¿Usar Plasma como shell para este usuario de Windows?\n\nSe aplica en el próximo inicio de sesión. Si Plasma falla una y otra vez, "
     L"Explorer se inicia solo. Para deshacerlo: abre este programa y elige \"Volver a Explorer\" (Ctrl+Mayús+Esc > Ejecutar nueva tarea lo abre)."},

    // installer
    {L"Plasma for Windows setup", L"Instalación de Plasma para Windows"},
    {L"Install from a zip file I already downloaded", L"Instalar desde un zip que ya descargué"},
    {L"Choose...", L"Elegir..."},
    {L"< Back", L"< Atrás"},
    {L"Next >", L"Siguiente >"},
    {L"Cancel", L"Cancelar"},
    {L"Install", L"Instalar"},
    {L"Finish", L"Finalizar"},
    {L"Choose the runtime zip first.", L"Primero elige el zip del runtime."},
    {L"Plasma runtime (*.zip)", L"Runtime de Plasma (*.zip)"},
    {L"Plasma for Windows control panel", L"Panel de control de Plasma para Windows"},
    {L"Welcome to Plasma for Windows.\n\nThis installs KDE Plasma as a native Windows program, for your user only "
     L"(no administrator rights, nothing outside your profile).\n\nYour current desktop is not changed: after "
     L"installing you can try Plasma next to Explorer, and only make it your shell if you want to.\n\nClick Next to continue.",
     L"Te damos la bienvenida a Plasma para Windows.\n\nSe instalará KDE Plasma como programa nativo de Windows, solo para tu usuario "
     L"(sin permisos de administrador y sin tocar nada fuera de tu perfil).\n\nTu escritorio actual no cambia: después de instalar "
     L"puedes probar Plasma junto a Explorer y usarlo como shell solo si quieres.\n\nHaz clic en Siguiente para continuar."},
    {L"Where should Plasma be installed?\n\nAbout 1.2 GB of free space is needed. The package is downloaded from the "
     L"project's GitHub releases; you can also install from a zip you already have.",
     L"¿Dónde quieres instalar Plasma?\n\nSe necesitan unos 1,2 GB libres. El paquete se descarga de las versiones del "
     L"proyecto en GitHub; también puedes instalar desde un zip que ya tengas."},
    {L"Installing Plasma...", L"Instalando Plasma..."},
    {L"Contacting GitHub...", L"Conectando con GitHub..."},
    {L"Verifying the download...", L"Comprobando la descarga..."},
    {L"Extracting (this takes a few minutes)...", L"Extrayendo (tarda unos minutos)..."},
    {L"Creating the Start menu shortcut...", L"Creando el acceso directo del menú Inicio..."},
    {L"Plasma is installed.", L"Plasma está instalado."},
    {L"Plasma is installed in:\n", L"Plasma está instalado en:\n"},
    {L"\n\nA \"Plasma for Windows\" shortcut was added to the Start menu. Click Finish to open the control panel, then try \"Start Plasma\".",
     L"\n\nSe añadió el acceso directo \"Plasma para Windows\" al menú Inicio. Haz clic en Finalizar para abrir el panel de control y prueba \"Iniciar Plasma\"."},
    {L"The installation did not finish:\n\n", L"La instalación no terminó:\n\n"},
    {L"\n\nNothing on your system was changed. Click Back to try again.",
     L"\n\nNo se cambió nada en tu sistema. Haz clic en Atrás para intentarlo de nuevo."},
    {L"checksum mismatch - the download is damaged, try again", L"la suma de comprobación no coincide: la descarga está dañada, inténtalo de nuevo"},
    {L"download incomplete", L"descarga incompleta"},
    {L"disk write failed", L"error al escribir en el disco"},
    {L"cannot run tar.exe", L"no se pudo ejecutar tar.exe"},
    {L"the package does not contain bin\\plasmashell.exe", L"el paquete no contiene bin\\plasmashell.exe"},

    // Qt app: intro, setup, dashboard
    {L"native on Windows 11", L"nativo en Windows 11"},
    {L"Welcome", L"Bienvenida"},
    {L"Compatibility", L"Compatibilidad"},
    {L"Location", L"Ubicación"},
    {L"Welcome to Plasma for Windows", L"Te damos la bienvenida a Plasma para Windows"},
    {L"KDE Plasma 6 as a native Windows program: desktop, panel, launcher, widgets and Dolphin, next to your Windows apps. "
     L"It installs for your user only, without administrator rights, and your current desktop does not change until you choose to try Plasma.",
     L"KDE Plasma 6 como programa nativo de Windows: escritorio, panel, lanzador, widgets y Dolphin, junto a tus apps de Windows. "
     L"Se instala solo para tu usuario, sin permisos de administrador, y tu escritorio actual no cambia hasta que elijas probar Plasma."},
    {L"Runs on Windows itself: no Linux, WSL or virtual machine", L"Funciona sobre Windows: sin Linux, WSL ni máquinas virtuales"},
    {L"Explorer comes back on its own if anything goes wrong", L"Explorer vuelve solo si algo sale mal"},
    {L"Themes, widgets and Kvantum from the KDE store", L"Temas, widgets y Kvantum desde la tienda de KDE"},
    {L"No telemetry, nothing leaves your PC", L"Sin telemetría: nada sale de tu PC"},
    {L"Checking your PC", L"Revisando tu PC"},
    {L"One moment...", L"Un momento..."},
    {L"Everything is ready for Plasma.", L"Todo está listo para Plasma."},
    {L"Plasma cannot be installed on this PC:", L"Plasma no se puede instalar en esta PC:"},
    {L"Any folder works. About 1.2 GB is needed; the package is downloaded from the project's GitHub releases.",
     L"Sirve cualquier carpeta. Se necesitan unos 1,2 GB; el paquete se descarga de las versiones del proyecto en GitHub."},
    {L"No file chosen", L"Ningún archivo elegido"},
    {L"Where should Plasma be installed?", L"¿Dónde quieres instalar Plasma?"},
    {L"The installation did not finish", L"La instalación no terminó"},
    {L"A \"Plasma for Windows\" shortcut was added to the Start menu. Open the control panel to try Plasma next to Explorer, or without it.",
     L"Se añadió el acceso directo \"Plasma para Windows\" al menú Inicio. Abre el panel de control para probar Plasma junto a Explorer o sin él."},
    {L"Nothing on your system was changed.", L"No se cambió nada en tu sistema."},
    {L"Open control panel", L"Abrir el panel de control"},
    {L"Try again", L"Intentar de nuevo"},
    {L"Plasma running", L"Plasma en marcha"},
    {L"Plasma stopped", L"Plasma detenido"},
    {L"Explorer running", L"Explorer en marcha"},
    {L"Explorer closed", L"Explorer cerrado"},
    {L"Test mode", L"Modo de prueba"},
    {L"Plasma is your shell", L"Plasma es tu shell"},
    {L"Tools", L"Herramientas"},
    {L"Check installation", L"Revisar la instalación"},
    {L"Reinstall...", L"Reinstalar..."},
    {L"Activity", L"Actividad"},
    {L"Working...", L"Trabajando..."},
    {L"Nothing yet - actions show their progress here.", L"Nada todavía: aquí verás el progreso de cada acción."},
    {L"Home", L"Inicio"},
    {L"Services", L"Servicios"},
    {L"System", L"Sistema"},
    {L"Quick actions", L"Acciones rápidas"},
    {L"Search", L"Buscar"},
    {L"Screenshot", L"Captura"},
    {L"Screenshots", L"Capturas de pantalla"},
    {L"Settings", L"Configuración"},
    {L"Parts of the Plasma session", L"Partes de la sesión de Plasma"},
    {L"Service", L"Servicio"},
    {L"App", L"Aplicación"},
    {L"Running", L"En marcha"},
    {L"Stopped", L"Detenido"},
    {L"Restart", L"Reiniciar"},
    {L"Start", L"Iniciar"},
    {L"Open", L"Abrir"},
    {L"Stop", L"Detener"},
    {L"Close", L"Cerrar"},
    {L"Whole screen", L"Pantalla completa"},
    {L"Active window", L"Ventana activa"},
    {L"Region", L"Región"},
    {L"Windows Security", L"Seguridad de Windows"},
    {L"Allow Plasma programs", L"Permitir los programas de Plasma"},
    {L"Controlled folder access is on and can block Dolphin and screenshots. Allow the Plasma programs; the protection stays on.", L"El acceso controlado a carpetas está activado y puede bloquear Dolphin y las capturas. Permite los programas de Plasma; la protección sigue activada."},
    {L"Controlled folder access is off: nothing to allow.", L"El acceso controlado a carpetas está desactivado: no hay nada que permitir."},
    {L"Copy log", L"Copiar registro"},
    {L"Desktop and panel", L"Escritorio y panel"},
    {L"Tray, notifications and screenshots", L"Bandeja, notificaciones y capturas"},
    {L"Alt+Tab switcher", L"Selector Alt+Tab"},
    {L"Global shortcuts", L"Atajos globales"},
    {L"Search (KRunner)", L"Búsqueda (KRunner)"},
    {L"Dolphin file manager", L"Gestor de archivos Dolphin"},
    {L"System Settings", L"Preferencias del sistema"},
    {L"Plasma programs allowed in Controlled folder access", L"Programas de Plasma permitidos en el acceso controlado a carpetas"},
    {L"Windows Security was not changed (cancelled)", L"No se cambió Seguridad de Windows (cancelado)"},
    {L"ERROR: Windows Security did not accept the change", L"ERROR: Seguridad de Windows no aceptó el cambio"},
    {L"ERROR: screenshots need the tray host (start Plasma first)", L"ERROR: las capturas necesitan el host de bandeja (inicia Plasma primero)"},
    // compatibility check
    {L"Windows 11 24H2 or newer", L"Windows 11 24H2 o posterior"},
    {L"64-bit (x64) processor", L"Procesador de 64 bits (x64)"},
    {L"Free disk space", L"Espacio libre en disco"},
    {L"Download available (GitHub)", L"Descarga disponible (GitHub)"},
    {L"not x64", L"no es x64"},
    {L"cannot read the target drive", L"no se puede leer la unidad de destino"},
    {L"no connection - you can install from a zip", L"sin conexión: puedes instalar desde un zip"},

    // log lines
    {L"Application menu written", L"Menú de aplicaciones escrito"},
    {L"ERROR: Explorer did not exit", L"ERROR: Explorer no se cerró"},
    {L"ERROR: could not remove the Shell value", L"ERROR: no se pudo quitar el valor Shell"},
    {L"ERROR: could not start explorer.exe", L"ERROR: no se pudo iniciar explorer.exe"},
    {L"ERROR: could not write the Shell value", L"ERROR: no se pudo escribir el valor Shell"},
    {L"ERROR: could not write the backup", L"ERROR: no se pudo escribir la copia"},
    {L"ERROR: no Plasma install found (bin\\plasmashell.exe missing)", L"ERROR: no se encontró Plasma (falta bin\\plasmashell.exe)"},
    {L"ERROR: no Plasma install found", L"ERROR: no se encontró Plasma"},
    {L"ERROR: plasmashell exited right away (see plasmashell.log)", L"ERROR: plasmashell se cerró enseguida (ver plasmashell.log)"},
    {L"ERROR: the session bus did not start (see dbus-daemon.log)", L"ERROR: el bus de sesión no arrancó (ver dbus-daemon.log)"},
    {L"Explorer exited (it will not be restarted by Windows)", L"Explorer se cerró (Windows no lo reiniciará)"},
    {L"Explorer is already running", L"Explorer ya está en marcha"},
    {L"Explorer is not running", L"Explorer no está en marcha"},
    {L"Explorer started", L"Explorer iniciado"},
    {L"WARNING: explorer.exe started but no taskbar yet", L"AVISO: explorer.exe arrancó pero aún no hay barra de tareas"},
    {L"Explorer restored as your shell (per-user value removed). Sign out and back in to finish.",
     L"Explorer restaurado como shell (se quitó el valor del usuario). Cierra sesión y vuelve a entrar para terminar."},
    {L"Plasma is already running", L"Plasma ya está en marcha"},
    {L"Plasma started", L"Plasma iniciado"},
    {L"Plasma was not running", L"Plasma no estaba en marcha"},
    {L"Refreshing Windows programs for the launcher in the background...", L"Actualizando en segundo plano los programas de Windows del lanzador..."},
    {L"Session bus already running", L"El bus de sesión ya está en marcha"},
    {L"Session bus started on 127.0.0.1:12443", L"Bus de sesión iniciado en 127.0.0.1:12443"},
    {L"Sign out and back in to use it. Recovery: Ctrl+Shift+Esc > Run new task > explorer.exe",
     L"Cierra sesión y vuelve a entrar para usarlo. Recuperación: Ctrl+Mayús+Esc > Ejecutar nueva tarea > explorer.exe"},
    {L"Test aborted, Explorer left running", L"Prueba cancelada, Explorer sigue en marcha"},
    {L"Test mode active: Explorer OFF, Plasma ON", L"Modo de prueba activo: Explorer apagado, Plasma encendido"},
    {L"Updating the application cache (kbuildsycoca6)...", L"Actualizando la caché de aplicaciones (kbuildsycoca6)..."},
    {L"WARNING: build-startmenu-desktops.ps1 not found - Windows programs will not appear in the launcher",
     L"AVISO: no se encontró build-startmenu-desktops.ps1; los programas de Windows no aparecerán en el lanzador"},
    {L"ERROR: start Plasma first", L"ERROR: primero inicia Plasma"},
    {L"ERROR: import-windows-taskbar.ps1 not found", L"ERROR: no se encontró import-windows-taskbar.ps1"},
    {L"No apps are pinned to the Windows taskbar.", L"No hay programas fijados en la barra de tareas de Windows."},
    {L"No pinned app could be matched.", L"No se pudo asociar ningún programa fijado."},
    {L"WARNING: could not start the safety guard", L"AVISO: no se pudo iniciar el temporizador de seguridad"},
    {L"Plasma failed to start - starting Explorer instead", L"Plasma no arrancó; se inicia Explorer en su lugar"},
    {L"plasmashell exited 3 times within 2 minutes - starting Explorer", L"plasmashell se cerró 3 veces en 2 minutos; se inicia Explorer"},
    {L"plasmashell is gone - restarting it", L"plasmashell se cerró; reiniciándolo"},
};

// Log lines that end in a path, name or number.
const Entry kPrefixes[] = {
    {L"Stopped: ", L"Detenido: "},
    {L"Not running: ", L"No estaba en marcha: "},
    {L"Started: ", L"Iniciado: "},
    {L"ERROR: could not start ", L"ERROR: no se pudo iniciar "},
    {L"ERROR: could not start ", L"ERROR: no se pudo iniciar "},
    {L"KDE data mirrored to %LOCALAPPDATA% (", L"Datos de KDE copiados a %LOCALAPPDATA% ("},
    {L"Plasma set as your shell: ", L"Plasma configurado como shell: "},
    {L"Shell restored from backup: ", L"Shell restaurado desde la copia: "},
    {L"Shell setting backed up: ", L"Ajuste de shell copiado: "},
    {L"Using Plasma at ", L"Usando Plasma en "},
    {L"Plasma folder set to ", L"Carpeta de Plasma: "},
    {L"Plasma installed in ", L"Plasma instalado en "},
    {L"Plasma session stopped (", L"Sesión de Plasma detenida ("},
    {L"Imported ", L"Importados "},
    {L"Closed ", L"Cerrados "},
    {L"Safety guard armed: Explorer comes back in ", L"Temporizador de seguridad activo: Explorer vuelve en "},
    {L"Downloading... ", L"Descargando... "},
    {L"cannot write ", L"no se puede escribir "},
    {L"cannot create ", L"no se puede crear "},
    {L"server answered HTTP ", L"el servidor respondió HTTP "},
    {L"connection failed (error ", L"falló la conexión (error "},
    {L"extraction failed (tar exit ", L"falló la extracción (código de tar "},
};

// Fragments inside composed lines.
const Entry kFragments[] = {
    {L"Desktop and panel", L"Escritorio y panel"},
    {L"Tray, notifications and screenshots", L"Bandeja, notificaciones y capturas"},
    {L"Alt+Tab switcher", L"Selector Alt+Tab"},
    {L"Global shortcuts", L"Atajos globales"},
    {L"Search (KRunner)", L"Búsqueda (KRunner)"},
    {L"Dolphin file manager", L"Gestor de archivos Dolphin"},
    {L"System Settings", L"Preferencias del sistema"},
    {L" - works, tested on 24H2/25H2", L" - funciona; probado en 24H2/25H2"},
    {L" - Windows 10 is not supported by this build", L" - esta versión no admite Windows 10"},
    {L"missing import: ", L"falta una dependencia: "},
    {L" needs ", L" necesita "},
    {L" (wrong install folder)", L" (carpeta de instalación incorrecta)"},
    {L" problem(s) found", L" problema(s) encontrados"},
    {L"runtime check passed (", L"la instalación está bien ("},
    {L" binaries)", L" binarios)"},
    {L" processes)", L" procesos)"},
    {L" other Explorer process(es) (folder windows)", L" procesos de Explorer adicionales (ventanas de carpetas)"},
    {L"Windows programs in the launcher: ", L"Programas de Windows en el lanzador: "},
    {L" pinned apps into the Plasma taskbar", L" programas fijados en la barra de Plasma"},
    {L" min unless you stop the test", L" min si no terminas la prueba"},
    {L" files)", L" archivos)"},
    {L" (no release published yet?)", L" (¿todavía no hay una versión publicada?)"},
};

} // namespace

bool UiIsSpanish()
{
    static const bool spanish = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_SPANISH;
    return spanish;
}

const wchar_t *T(const wchar_t *en)
{
    if (!UiIsSpanish())
        return en;
    for (const Entry &e : kStrings)
        if (wcscmp(e.en, en) == 0)
            return e.es;
    return en;
}

std::wstring TrLog(const std::wstring &line)
{
    if (!UiIsSpanish())
        return line;
    for (const Entry &e : kStrings)
        if (line == e.en)
            return e.es;
    std::wstring out = line;
    for (const Entry &e : kPrefixes) {
        const size_t n = wcslen(e.en);
        if (out.compare(0, n, e.en) == 0) {
            out = e.es + out.substr(n);
            break;
        }
    }
    for (const Entry &e : kFragments) {
        const size_t pos = out.find(e.en);
        if (pos != std::wstring::npos)
            out.replace(pos, wcslen(e.en), e.es);
    }
    return out;
}

} // namespace pw
