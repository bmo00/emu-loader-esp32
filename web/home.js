// Texts of the home page in each language. English is in index.html; the language is the one of the
// ?lang= of the address, the one chosen before (shared with the installer) or the browser's.
const REPO = 'https://github.com/bmo00/emu-loader-esp32';
const LANGS = ['en', 'es', 'pt', 'it', 'fr'];
const T = {
  title: [
    'Menú de arranque para los emuladores ESPectrum, CPCESP y MSPX',
    'Menu de arranque para os emuladores ESPectrum, CPCESP e MSPX',
    'Menu di avvio per gli emulatori ESPectrum, CPCESP e MSPX',
    'Menu de démarrage pour les émulateurs ESPectrum, CPCESP et MSPX',
  ],
  intro: [
    'Para placas ESP32 con salida VGA y ranura de tarjeta SD. La tarjeta almacena varias versiones de cada emulador (ZX Spectrum, Amstrad CPC y MSX) y, al encender la placa, el menú inicia la seleccionada. Cada versión conserva su propia configuración.',
    'Para placas ESP32 com saída VGA e ranhura para cartão SD. O cartão guarda várias versões de cada emulador (ZX Spectrum, Amstrad CPC e MSX) e, ao ligar a placa, o menu inicia a selecionada. Cada versão conserva a sua própria configuração.',
    'Per schede ESP32 con uscita VGA e slot per scheda SD. La scheda SD contiene più versioni di ogni emulatore (ZX Spectrum, Amstrad CPC e MSX) e, all’accensione, il menu avvia quella selezionata. Ogni versione conserva le proprie impostazioni.',
    'Pour les cartes ESP32 avec sortie VGA et lecteur de carte SD. La carte SD contient plusieurs versions de chaque émulateur (ZX Spectrum, Amstrad CPC et MSX) et, à la mise sous tension, le menu lance celle qui est sélectionnée. Chaque version conserve ses propres réglages.',
  ],
  install: ['Instalador web', 'Instalador web', 'Installatore web', 'Installateur web'],
  features: ['Características', 'Características', 'Caratteristiche', 'Fonctionnalités'],
  docs: ['Documentación', 'Documentação (em inglês)', 'Documentazione (in inglese)', 'Documentation (en anglais)'],
  browsers: [
    'El instalador requiere Chrome, Edge u Opera en un ordenador y un cable USB. Permite hacer una copia de seguridad de la placa antes de la instalación.',
    'O instalador requer o Chrome, Edge ou Opera num computador e um cabo USB. Permite fazer uma cópia de segurança da placa antes da instalação.',
    'L’installatore richiede Chrome, Edge o Opera su un computer e un cavo USB. Consente di eseguire un backup della scheda prima dell’installazione.',
    'L’installateur nécessite Chrome, Edge ou Opera sur un ordinateur et un câble USB. Il permet de sauvegarder la carte avant l’installation.',
  ],
  how: ['Puesta en marcha', 'Primeiros passos', 'Per iniziare', 'Mise en route'],
  how1: [
    'Instalar el loader desde el navegador, por USB.',
    'Instalar o loader a partir do navegador, por USB.',
    'Installare il loader dal browser, via USB.',
    'Installer le loader depuis le navigateur, par USB.',
  ],
  how2: [
    'Copiar las imágenes de los emuladores en la tarjeta SD, o descargarlas por WiFi.',
    'Copiar as imagens dos emuladores para o cartão SD, ou descarregá-las por WiFi.',
    'Copiare le immagini degli emulatori sulla scheda SD, o scaricarle via WiFi.',
    'Copier les images des émulateurs sur la carte SD, ou les télécharger par WiFi.',
  ],
  how3: [
    'Encender la placa y seleccionar un emulador. El botón de reset vuelve al menú.',
    'Ligar a placa e selecionar um emulador. O botão de reset volta ao menu.',
    'Accendere la scheda e selezionare un emulatore. Il pulsante di reset riporta al menu.',
    'Allumer la carte et sélectionner un émulateur. Le bouton reset ramène au menu.',
  ],
  menu: ['Menú', 'Menu', 'Menu', 'Menu'],
  'menu-text': [
    'Cuatro vistas y seis temas, en cinco idiomas. Inicio directo de la versión elegida para cada tecla numérica, arranque automático y ayuda en pantalla.',
    'Quatro vistas e seis temas, em cinco idiomas. Início direto da versão escolhida para cada tecla numérica, arranque automático e ajuda no ecrã.',
    'Quattro viste e sei temi, in cinque lingue. Avvio diretto della versione scelta per ogni tasto numerico, avvio automatico e aiuto sullo schermo.',
    'Quatre vues et six thèmes, en cinq langues. Lancement direct de la version choisie pour chaque touche numérique, démarrage automatique et aide à l’écran.',
  ],
  versions: ['Emuladores y versiones', 'Emuladores e versões', 'Emulatori e versioni', 'Émulateurs et versions'],
  'versions-text': [
    'Varias versiones de ESPectrum, CPCESP y MSPX en la misma tarjeta, en formato .bin, .upg o .zip. Se pueden configurar hasta 32 emuladores adicionales.',
    'Várias versões do ESPectrum, CPCESP e MSPX no mesmo cartão, em formato .bin, .upg ou .zip. Podem configurar-se até 32 emuladores adicionais.',
    'Più versioni di ESPectrum, CPCESP e MSPX sulla stessa scheda SD, in formato .bin, .upg o .zip. Si possono configurare fino a 32 emulatori aggiuntivi.',
    'Plusieurs versions d’ESPectrum, CPCESP et MSPX sur la même carte SD, au format .bin, .upg ou .zip. Jusqu’à 32 émulateurs supplémentaires peuvent être configurés.',
  ],
  flash: ['Flasheo optimizado', 'Gravação otimizada', 'Scrittura ottimizzata', 'Flashage optimisé'],
  'flash-text': [
    'Solo se escriben los sectores de la flash que difieren y se verifica el resultado. La versión ya cargada se inicia sin flashear. Las placas con 16 MB mantienen varios emuladores grabados a la vez.',
    'Só se escrevem os setores da flash que diferem e verifica-se o resultado. A versão já carregada inicia-se sem gravação. As placas com 16 MB mantêm vários emuladores gravados ao mesmo tempo.',
    'Si scrivono solo i settori della flash che differiscono e si verifica il risultato. La versione già caricata si avvia senza riscrittura. Le schede con 16 MB mantengono più emulatori scritti allo stesso tempo.',
    'Seuls les secteurs de la flash qui diffèrent sont écrits, et le résultat est vérifié. La version déjà chargée démarre sans flashage. Les cartes de 16 Mo gardent plusieurs émulateurs flashés à la fois.',
  ],
  settings: [
    'Configuración por versión',
    'Configuração por versão',
    'Impostazioni per versione',
    'Réglages par version',
  ],
  'settings-text': [
    'La configuración de cada versión se guarda en la tarjeta al cargar otra y se restaura al volver a utilizarla. Una versión nueva puede heredar la de la anterior.',
    'A configuração de cada versão guarda-se no cartão ao carregar outra e restaura-se ao voltar a utilizá-la. Uma versão nova pode herdar a da anterior.',
    'Le impostazioni di ogni versione si salvano sulla scheda SD quando se ne carica un’altra e si ripristinano al riutilizzo. Una versione nuova può ereditare quelle della precedente.',
    'Les réglages de chaque version sont enregistrés sur la carte SD lorsqu’une autre est chargée, puis restaurés à sa réutilisation. Une nouvelle version peut hériter de ceux de la précédente.',
  ],
  roms: ['ROMs personalizadas', 'ROMs personalizadas', 'ROM personalizzate', 'ROM personnalisées'],
  'roms-text': [
    'ROMs personalizadas de 48K, 128K y TK para ESPectrum, elegidas en la tarjeta. El loader las incluye al flashear el emulador.',
    'ROMs personalizadas de 48K, 128K e TK para o ESPectrum, escolhidas no cartão. O loader inclui-as ao gravar o emulador.',
    'ROM personalizzate 48K, 128K e TK per ESPectrum, scelte sulla scheda SD. Il loader le include quando scrive l’emulatore.',
    'ROM personnalisées 48K, 128K et TK pour ESPectrum, choisies sur la carte SD. Le loader les intègre lors du flashage de l’émulateur.',
  ],
  images: [
    'Identificación de imágenes',
    'Identificação de imagens',
    'Identificazione delle immagini',
    'Identification des images',
  ],
  'images-text': [
    'Cada imagen se identifica por su contenido: versión, fecha, origen y si es oficial. Las que no son compatibles con la placa se señalan y no se flashean.',
    'Cada imagem é identificada pelo seu conteúdo: versão, data, origem e se é oficial. As que não são compatíveis com a placa são assinaladas e não são gravadas.',
    'Ogni immagine è identificata dal contenuto: versione, data, origine e se è ufficiale. Quelle non compatibili con la scheda sono segnalate e non vengono scritte.',
    'Chaque image est identifiée par son contenu : version, date, origine et caractère officiel. Celles qui ne sont pas compatibles avec la carte sont signalées et ne sont pas flashées.',
  ],
  boards: ['Detección de la placa', 'Deteção da placa', 'Rilevamento della scheda', 'Détection de la carte'],
  'boards-text': [
    'Detección automática del modelo y de su PSRAM. Los emuladores se inician ya configurados para la placa.',
    'Deteção automática do modelo e da sua PSRAM. Os emuladores iniciam-se já configurados para a placa.',
    'Rilevamento automatico del modello e della sua PSRAM. Gli emulatori si avviano già configurati per la scheda.',
    'Détection automatique du modèle et de sa PSRAM. Les émulateurs démarrent déjà configurés pour la carte.',
  ],
  video: ['Vídeo', 'Vídeo', 'Video', 'Vidéo'],
  'video-text': [
    'Modos VGA a 60 y 50 Hz, y modos CRT a 15 kHz para televisores. En el primer arranque se busca un modo compatible.',
    'Modos VGA a 60 e 50 Hz, e modos CRT a 15 kHz para televisores. No primeiro arranque procura-se um modo compatível.',
    'Modi VGA a 60 e 50 Hz, e modi CRT a 15 kHz per televisori. Al primo avvio si cerca un modo compatibile.',
    'Modes VGA à 60 et 50 Hz, et modes CRT à 15 kHz pour téléviseurs. Au premier démarrage, un mode compatible est recherché.',
  ],
  controllers: [
    'Teclados, joysticks y ratones',
    'Teclados, joysticks e ratos',
    'Tastiere, joystick e mouse',
    'Claviers, joysticks et souris',
  ],
  'controllers-text': [
    'Teclados PS/2 y de ZX Spectrum, joysticks DB9 (Atari y Mega Drive) y ratón PS/2. El menú se puede manejar por completo con un joystick.',
    'Teclados PS/2 e de ZX Spectrum, joysticks DB9 (Atari e Mega Drive) e rato PS/2. O menu pode ser utilizado por completo com um joystick.',
    'Tastiere PS/2 e ZX Spectrum, joystick DB9 (Atari e Mega Drive) e mouse PS/2. Il menu si può usare interamente con un joystick.',
    'Claviers PS/2 et ZX Spectrum, joysticks DB9 (Atari et Mega Drive) et souris PS/2. Le menu peut être entièrement utilisé avec un joystick.',
  ],
  bluetooth: ['Bluetooth', 'Bluetooth', 'Bluetooth', 'Bluetooth'],
  'bluetooth-text': [
    'Mandos de Xbox, PlayStation, Switch, Wii, 8BitDo y otros, con indicación de batería. Un único emparejamiento sirve para el loader y los emuladores compatibles con Bluetooth.',
    'Comandos de Xbox, PlayStation, Switch, Wii, 8BitDo e outros, com indicação da bateria. Um único emparelhamento serve para o loader e os emuladores compatíveis com Bluetooth.',
    'Controller Xbox, PlayStation, Switch, Wii, 8BitDo e altri, con indicazione della batteria. Un’unica associazione vale per il loader e gli emulatori compatibili con il Bluetooth.',
    'Manettes Xbox, PlayStation, Switch, Wii, 8BitDo et autres, avec indication de la batterie. Un seul appairage sert au loader et aux émulateurs compatibles Bluetooth.',
  ],
  wifi: ['Gestión por WiFi', 'Gestão por WiFi', 'Gestione via WiFi', 'Gestion par WiFi'],
  'wifi-text': [
    'Página web de la placa, para móvil y ordenador: subir y organizar imágenes, iniciar una versión y cambiar logos y ajustes.',
    'Página web da placa, para telemóvel e computador: enviar e organizar imagens, iniciar uma versão e alterar logótipos e definições.',
    'Pagina web della scheda, per telefono e computer: caricare e organizzare immagini, avviare una versione e modificare loghi e impostazioni.',
    'Page web de la carte, pour téléphone et ordinateur : envoyer et organiser des images, lancer une version, modifier les logos et les réglages.',
  ],
  online: ['Descargas en línea', 'Transferências em linha', 'Download online', 'Téléchargements en ligne'],
  'online-text': [
    'Búsqueda de versiones nuevas de los emuladores y descarga directa a la tarjeta, con comprobación de integridad, desde la página web o desde la placa.',
    'Pesquisa de versões novas dos emuladores e transferência direta para o cartão, com verificação de integridade, a partir da página web ou da placa.',
    'Ricerca di nuove versioni degli emulatori e download diretto sulla scheda SD, con verifica dell’integrità, dalla pagina web o dalla scheda.',
    'Recherche de nouvelles versions des émulateurs et téléchargement direct sur la carte SD, avec contrôle d’intégrité, depuis la page web ou la carte.',
  ],
  sd: ['Explorador de la tarjeta SD', 'Explorador do cartão SD', 'Esplora la scheda SD', 'Explorateur de la carte SD'],
  'sd-text': [
    'Gestión completa de la tarjeta desde el navegador: subir, descargar, renombrar, mover y borrar ficheros. Indica los emuladores compatibles con cada fichero.',
    'Gestão completa do cartão a partir do navegador: enviar, descarregar, mudar o nome, mover e apagar ficheiros. Indica os emuladores compatíveis com cada ficheiro.',
    'Gestione completa della scheda SD dal browser: caricare, scaricare, rinominare, spostare ed eliminare file. Indica gli emulatori compatibili con ogni file.',
    'Gestion complète de la carte SD depuis le navigateur : envoyer, télécharger, renommer, déplacer et supprimer des fichiers. Les émulateurs compatibles avec chaque fichier sont indiqués.',
  ],
  ftp: ['Servidor FTP', 'Servidor FTP', 'Server FTP', 'Serveur FTP'],
  'ftp-text': [
    'Acceso opcional a la tarjeta desde programas como FileZilla o WinSCP, con o sin usuario y contraseña.',
    'Acesso opcional ao cartão a partir de programas como o FileZilla ou o WinSCP, com ou sem utilizador e palavra-passe.',
    'Accesso facoltativo alla scheda SD da programmi come FileZilla o WinSCP, con o senza utente e password.',
    'Accès facultatif à la carte SD depuis des programmes comme FileZilla ou WinSCP, avec ou sans utilisateur et mot de passe.',
  ],
  nvs: ['Explorador NVS', 'Explorador NVS', 'Esplora NVS', 'Explorateur NVS'],
  'nvs-text': [
    'Consulta, edición y comparación de la configuración que los emuladores guardan en la memoria flash.',
    'Consulta, edição e comparação da configuração que os emuladores guardam na memória flash.',
    'Consultazione, modifica e confronto delle impostazioni che gli emulatori conservano nella memoria flash.',
    'Consultation, modification et comparaison des réglages que les émulateurs conservent dans la mémoire flash.',
  ],
  diag: ['Diagnóstico', 'Diagnóstico', 'Diagnostica', 'Diagnostic'],
  'diag-text': [
    'Memoria y carga del procesador en tiempo real, capturas de pantalla, registro en la tarjeta e informes de fallos.',
    'Memória e carga do processador em tempo real, capturas de ecrã, registo no cartão e relatórios de falhas.',
    'Memoria e carico del processore in tempo reale, schermate, registro sulla scheda SD e rapporti sugli errori.',
    'Mémoire et charge du processeur en temps réel, captures d’écran, journal sur la carte SD et rapports de panne.',
  ],
  update: ['Actualización del loader', 'Atualização do loader', 'Aggiornamento del loader', 'Mise à jour du loader'],
  'update-text': [
    'Por WiFi, mediante un fichero o desde la tarjeta. Una interrupción de la alimentación durante el proceso no deja la placa sin loader.',
    'Por WiFi, através de um ficheiro ou a partir do cartão. Uma falha de energia durante o processo não deixa a placa sem loader.',
    'Via WiFi, da un file o dalla scheda SD. Un’interruzione dell’alimentazione durante il processo non lascia la scheda senza loader.',
    'Par WiFi, à partir d’un fichier ou de la carte SD. Une coupure d’alimentation pendant l’opération ne laisse pas la carte sans loader.',
  ],
  all: [
    'Lista completa de características',
    'Lista completa de características (em inglês)',
    'Elenco completo delle caratteristiche (in inglese)',
    'Liste complète des fonctionnalités (en anglais)',
  ],
  shots: ['Capturas de pantalla', 'Capturas de ecrã', 'Schermate', 'Captures d’écran'],
  'shot-menu': ['Vista de lista', 'Vista em lista', 'Vista a elenco', 'Vue liste'],
  'shot-menu-carousel': ['Vista de carrusel', 'Vista em carrossel', 'Vista a carosello', 'Vue carrousel'],
  'shot-menu-minimal': ['Vista minimalista', 'Vista minimalista', 'Vista minimale', 'Vue minimaliste'],
  'shot-themes': ['Los seis temas', 'Os seis temas', 'I sei temi', 'Les six thèmes'],
  'shot-versions': ['Descargas en línea', 'Transferências em linha', 'Download online', 'Téléchargements en ligne'],
  'shot-help': ['Ayuda en pantalla', 'Ajuda no ecrã', 'Aiuto sullo schermo', 'Aide à l’écran'],
  'shot-video-modes': ['Modos de vídeo', 'Modos de vídeo', 'Modi video', 'Modes vidéo'],
  'shot-bluetooth': ['Bluetooth', 'Bluetooth', 'Bluetooth', 'Bluetooth'],
  'shot-wifi': ['Modo WiFi', 'Modo WiFi', 'Modo WiFi', 'Mode WiFi'],
  'shot-options': ['Opciones', 'Opções', 'Opzioni', 'Options'],
  'shot-slots': [
    'Huecos de la flash, en placas con 16 MB',
    'Espaços da flash, em placas com 16 MB',
    'Spazi della flash, su schede con 16 MB',
    'Emplacements de la flash, sur les cartes de 16 Mo',
  ],
  'shot-info': [
    'Información de la placa',
    'Informação da placa',
    'Informazioni sulla scheda',
    'Informations sur la carte',
  ],
  'shot-custom-roms': ['ROMs personalizadas', 'ROMs personalizadas', 'ROM personalizzate', 'ROM personnalisées'],
  'shot-osk': ['Teclado en pantalla', 'Teclado no ecrã', 'Tastiera sullo schermo', 'Clavier à l’écran'],
  'shot-web': [
    'Emuladores, en la página web de la placa',
    'Emuladores, na página web da placa',
    'Emulatori, nella pagina web della scheda',
    'Émulateurs, sur la page web de la carte',
  ],
  'shot-web-sd': [
    'Explorador de la tarjeta SD',
    'Explorador do cartão SD',
    'Esplora la scheda SD',
    'Explorateur de la carte SD',
  ],
  'shot-web-versions': ['Versiones nuevas', 'Versões novas', 'Nuove versioni', 'Nouvelles versions'],
  'shot-web-nvs': ['Explorador NVS', 'Explorador NVS', 'Esplora NVS', 'Explorateur NVS'],
  supported: ['Placas compatibles', 'Placas compatíveis', 'Schede supportate', 'Cartes prises en charge'],
  code: ['Código fuente', 'Código-fonte', 'Codice sorgente', 'Code source'],
  releases: ['Versiones publicadas', 'Versões publicadas', 'Versioni pubblicate', 'Versions publiées'],
  changes: ['Registro de cambios', 'Registo de alterações', 'Registro delle modifiche', 'Journal des modifications'],
  roadmap: ['Hoja de ruta', 'Planeamento', 'Roadmap', 'Feuille de route'],
  issues: ['Informar de un problema', 'Comunicar um problema', 'Segnala un problema', 'Signaler un problème'],
  independent: [
    'Emu Loader ESP32 es un proyecto independiente: el autor de los emuladores no lo desarrolla ni le da soporte. Los problemas con el loader se notifican en las issues de su repositorio.',
    'O Emu Loader ESP32 é um projeto independente: o autor dos emuladores não o desenvolve nem lhe dá suporte. Os problemas com o loader comunicam-se nas issues do seu repositório.',
    'Emu Loader ESP32 è un progetto indipendente: l’autore degli emulatori non lo sviluppa né lo supporta. I problemi con il loader si segnalano nelle issue del suo repository.',
    'Emu Loader ESP32 est un projet indépendant : l’auteur des émulateurs ne le développe pas et n’en assure pas le support. Les problèmes avec le loader se signalent dans les issues de son dépôt.',
  ],
};

const select = document.getElementById('lang');
const elements = [...document.querySelectorAll('[data-t]')].map(e => ({ e, english: e.textContent }));

// The documentation is in English and Spanish: the other languages read the English one.
function link(doc, spanish) {
  if (doc === 'README') return `${REPO}/blob/main/README${spanish ? '.es' : ''}.md`;
  if (doc === 'features') return `${REPO}/blob/main/README${spanish ? '.es.md#características' : '.md#features'}`;
  return `${REPO}/blob/main/docs/${spanish ? 'es' : 'en'}/${doc}`;
}

function show(lang) {
  const n = LANGS.indexOf(lang) - 1;
  document.documentElement.lang = lang;
  for (const { e, english } of elements) e.textContent = n < 0 ? english : T[e.dataset.t][n];
  for (const a of document.querySelectorAll('[data-doc]')) a.href = link(a.dataset.doc, lang === 'es');
  select.value = lang;
}

const asked = new URLSearchParams(location.search).get('lang');
if (LANGS.includes(asked)) localStorage.setItem('lang', asked);
const first = localStorage.getItem('lang') || (navigator.language || 'en').slice(0, 2);
show(LANGS.includes(first) ? first : 'en');
select.onchange = () => {
  localStorage.setItem('lang', select.value);
  show(select.value);
};
