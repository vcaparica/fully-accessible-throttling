// Every sentence the installer says, in English and in Portuguese. %1, %2 and %3 are filled in by say().
#pragma once

struct Words {
  const wchar_t* title;            // %1 version
  const wchar_t* about;
  const wchar_t* status_label;
  const wchar_t* install;
  const wchar_t* uninstall;
  const wchar_t* updates;
  const wchar_t* close;
  const wchar_t* no_game;
  const wchar_t* clean;            // %1 folder
  const wchar_t* installed;        // %1 folder, %2 version
  const wchar_t* installed_older;  // %1 folder, %2 version, %3 this installer's version
  const wchar_t* installed_plain;  // %1 folder
  const wchar_t* foreign;          // %1 folder
  const wchar_t* checking;
  const wchar_t* ask_folder;
  const wchar_t* pick_title;
  const wchar_t* not_the_game;
  const wchar_t* running;
  const wchar_t* other_build;
  const wchar_t* replace_foreign;
  const wchar_t* install_done;
  const wchar_t* cannot_write;     // %1 file or folder
  const wchar_t* not_installed;
  const wchar_t* ask_uninstall;    // %1 folder
  const wchar_t* uninstall_done;
  const wchar_t* newest;           // %1 version
  const wchar_t* newer;            // %1 new version, %2 this one
  const wchar_t* check_failed;
  const wchar_t* damaged;
};

inline constexpr Words kEnglish = {
    L"Fully Accessible Throttling %1 Setup",
    L"Fully Accessible Throttling makes Full Throttle Remastered playable by ear. This is a public beta.",
    L"&Status:",
    L"&Install Mod",
    L"&Uninstall Mod",
    L"Check for U&pdates",
    L"&Close",
    L"Full Throttle Remastered was not found in Steam. Install Mod will ask you for its folder.",
    L"Game found in %1. The mod is not installed.",
    L"Game found in %1. Version %2 of the mod is installed.",
    L"Game found in %1. Version %2 of the mod is installed. This installer has version %3.",
    L"Game found in %1. An earlier version of the mod, one without a number, is installed. This installer has version %3.",
    L"Game found in %1. The mod is not installed. There is a version.dll of another program.",
    L"Checking for a newer version...",
    L"Full Throttle Remastered was not found in Steam. Choose its folder, the one that holds Throttle.exe.",
    L"The folder of Full Throttle Remastered, with Throttle.exe in it",
    L"Throttle.exe is not in that folder. Nothing was changed.",
    L"The game is running. Close it and try again.",
    L"This copy of the game is not build 1.1.891868, the only one the mod supports for now. "
    L"With another build the mod says so and turns itself off, and the game runs as usual. Install anyway?",
    L"There is already a version.dll in the game's folder, from another mod or tool. The two cannot work together. "
    L"Replace it? It is kept as version.dll.before-mod and comes back when you uninstall this mod.",
    L"The mod is installed. Start the game from Steam. After some seconds you hear that Fully Accessible Throttling is loaded.",
    L"Could not write or delete %1. If the game is running, close it. Otherwise run this installer as administrator.",
    L"The mod is not installed. Nothing was changed.",
    L"Remove the mod from %1? Its settings and logs are deleted too. The game's files and your saved games are not touched.",
    L"The mod was removed. The game is as it was before.",
    L"You have the newest version, %1.",
    L"Version %1 is available. You have %2. Open its page in your browser, to download it?",
    L"The check could not be made. Look at your connection to the Internet and try again later.",
    L"This installer is damaged. Download it again.",
};

inline constexpr Words kPortuguese = {
    L"Instalador do Fully Accessible Throttling %1",
    L"O Fully Accessible Throttling torna o Full Throttle Remastered jogável de ouvido. Esta é uma versão beta pública.",
    L"&Situação:",
    L"&Instalar o mod",
    L"&Desinstalar o mod",
    L"&Verificar atualizações",
    L"&Fechar",
    L"O Full Throttle Remastered não foi encontrado na Steam. Instalar o mod vai pedir a pasta dele.",
    L"Jogo encontrado em %1. O mod não está instalado.",
    L"Jogo encontrado em %1. A versão %2 do mod está instalada.",
    L"Jogo encontrado em %1. A versão %2 do mod está instalada. Este instalador tem a versão %3.",
    L"Jogo encontrado em %1. Uma versão anterior do mod, sem número, está instalada. Este instalador tem a versão %3.",
    L"Jogo encontrado em %1. O mod não está instalado. Há um version.dll de outro programa.",
    L"Procurando uma versão mais nova...",
    L"O Full Throttle Remastered não foi encontrado na Steam. Escolha a pasta dele, aquela onde está o Throttle.exe.",
    L"A pasta do Full Throttle Remastered, onde está o Throttle.exe",
    L"O Throttle.exe não está nessa pasta. Nada foi alterado.",
    L"O jogo está aberto. Feche o jogo e tente de novo.",
    L"Esta cópia do jogo não é a versão 1.1.891868, a única compatível com o mod por enquanto. "
    L"Com outra versão, o mod avisa e se desliga, e o jogo funciona como sempre. Instalar mesmo assim?",
    L"Já existe um version.dll na pasta do jogo, de outro mod ou ferramenta. Os dois não funcionam juntos. "
    L"Substituir? Ele fica guardado como version.dll.before-mod e volta quando você desinstalar este mod.",
    L"O mod está instalado. Abra o jogo pela Steam. Depois de alguns segundos você ouve que o Fully Accessible Throttling foi carregado.",
    L"Não foi possível gravar ou apagar %1. Se o jogo estiver aberto, feche-o. Se não, execute este instalador como administrador.",
    L"O mod não está instalado. Nada foi alterado.",
    L"Remover o mod de %1? As configurações e os registros dele também são apagados. Os arquivos do jogo e os seus jogos salvos não são tocados.",
    L"O mod foi removido. O jogo está como era antes.",
    L"Você tem a versão mais nova, %1.",
    L"A versão %1 está disponível. Você tem a %2. Abrir a página dela no navegador, para baixar?",
    L"Não foi possível verificar. Confira a sua conexão com a Internet e tente de novo mais tarde.",
    L"Este instalador está danificado. Baixe-o de novo.",
};
