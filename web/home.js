// Texts of the home page in each language. English is in index.html; the language is the one of the
// ?lang= of the address, the one chosen before (shared with the installer) or the browser's.
const REPO = 'https://github.com/bmo00/emu-loader-esp32';
const LANGS = ['en', 'es', 'pt', 'it', 'fr'];
// prettier-ignore
const T = {
  title: ['Todos tus emuladores en la tarjeta SD, y un menú para elegir', 'Todos os emuladores no cartão SD, e um menu para escolher', 'Tutti gli emulatori sulla scheda SD, e un menu per scegliere', 'Tous vos émulateurs sur la carte SD, et un menu pour choisir'],
  intro: [
    'Menú de arranque para placas ESP32 con VGA y ranura de tarjeta SD. Ejecuta ESPectrum (ZX Spectrum), CPCESP (Amstrad CPC) y MSPX (MSX), en la versión que quieras, cada una con su propia configuración.',
    'Menu de arranque para placas ESP32 com VGA e ranhura de cartão SD. Executa o ESPectrum (ZX Spectrum), o CPCESP (Amstrad CPC) e o MSPX (MSX), na versão que quiser, cada uma com a sua própria configuração.',
    'Menu di avvio per schede ESP32 con VGA e slot per scheda SD. Esegue ESPectrum (ZX Spectrum), CPCESP (Amstrad CPC) e MSPX (MSX), nella versione che vuoi, ognuna con le proprie impostazioni.',
    'Menu de démarrage pour cartes ESP32 avec VGA et lecteur de carte SD. Il exécute ESPectrum (ZX Spectrum), CPCESP (Amstrad CPC) et MSPX (MSX), dans la version de votre choix, chacune avec ses propres réglages.',
  ],
  install: ['Instalar desde el navegador', 'Instalar a partir do navegador', 'Installa dal browser', 'Installer depuis le navigateur'],
  features: ['Características', 'Características', 'Caratteristiche', 'Fonctionnalités'],
  docs: ['Documentación', 'Documentação (em inglês)', 'Documentazione (in inglese)', 'Documentation (en anglais)'],
  browsers: [
    'El instalador necesita Chrome, Edge u Opera en un ordenador, y un cable USB. Antes puede hacer una copia de la placa.',
    'O instalador precisa do Chrome, Edge ou Opera num computador, e de um cabo USB. Antes pode fazer uma cópia da placa.',
    'L’installatore richiede Chrome, Edge o Opera su un computer e un cavo USB. Prima può fare una copia della scheda.',
    'L’installateur nécessite Chrome, Edge ou Opera sur un ordinateur, et un câble USB. Il peut d’abord sauvegarder la carte.',
  ],
  how: ['Cómo funciona', 'Como funciona', 'Come funziona', 'Comment ça marche'],
  how1: ['Instala el loader por USB, una sola vez.', 'Instale o loader por USB, uma só vez.', 'Installa il loader via USB, una sola volta.', 'Installez le loader par USB, une seule fois.'],
  how2: [
    'Copia las imágenes de los emuladores a la tarjeta, o descárgalas por WiFi.',
    'Copie as imagens dos emuladores para o cartão, ou descarregue-as por WiFi.',
    'Copia le immagini degli emulatori sulla scheda SD, o scaricale via WiFi.',
    'Copiez les images des émulateurs sur la carte SD, ou téléchargez-les par WiFi.',
  ],
  how3: [
    'Enciende la placa y elige uno. Con el botón de reset vuelves al menú.',
    'Ligue a placa e escolha um. Com o botão de reset volta ao menu.',
    'Accendi la scheda e scegline uno. Con il pulsante di reset torni al menu.',
    'Allumez la carte et choisissez-en un. Le bouton reset ramène au menu.',
  ],
  menu: ['Menú', 'Menu', 'Menu', 'Menu'],
  'menu-text': [
    'Cuatro vistas y seis temas, en cinco idiomas. Una tarjeta por emulador, teclas numéricas para arrancarlo al momento, autoarranque y ayuda en pantalla.',
    'Quatro vistas e seis temas, em cinco idiomas. Um cartão por emulador, teclas numéricas para o arrancar de imediato, arranque automático e ajuda no ecrã.',
    'Quattro viste e sei temi, in cinque lingue. Un riquadro per emulatore, tasti numerici per avviarlo subito, avvio automatico e aiuto sullo schermo.',
    'Quatre vues et six thèmes, en cinq langues. Une fiche par émulateur, touches numériques pour le lancer aussitôt, démarrage automatique et aide à l’écran.',
  ],
  versions: ['Emuladores y versiones', 'Emuladores e versões', 'Emulatori e versioni', 'Émulateurs et versions'],
  'versions-text': [
    'ESPectrum, CPCESP y MSPX, con tantas versiones de cada uno como quepan en la tarjeta, en .bin, .upg o .zip. Hasta 16 emuladores más con una línea en un fichero de texto.',
    'ESPectrum, CPCESP e MSPX, com tantas versões de cada um quantas couberem no cartão, em .bin, .upg ou .zip. Até mais 16 emuladores com uma linha num ficheiro de texto.',
    'ESPectrum, CPCESP e MSPX, con tutte le versioni che entrano nella scheda SD, in .bin, .upg o .zip. Fino ad altri 16 emulatori con una riga in un file di testo.',
    'ESPectrum, CPCESP et MSPX, avec autant de versions que la carte SD peut en contenir, en .bin, .upg ou .zip. Jusqu’à 16 émulateurs de plus avec une ligne dans un fichier texte.',
  ],
  flash: ['Solo lo que cambia', 'Só o que muda', 'Solo ciò che cambia', 'Seulement ce qui change'],
  'flash-text': [
    'Solo se escriben los sectores de la flash que cambian, y se comprueba el resultado. La versión que ya está en la placa arranca sin flashear.',
    'Só se escrevem os setores da flash que mudam, e o resultado é verificado. A versão que já está na placa arranca sem gravar.',
    'Si scrivono solo i settori della flash che cambiano, e il risultato viene verificato. La versione già sulla scheda si avvia senza riscrivere nulla.',
    'Seuls les secteurs de la flash qui changent sont écrits, et le résultat est vérifié. La version déjà sur la carte démarre sans rien réécrire.',
  ],
  settings: ['Configuración de cada versión', 'Configuração de cada versão', 'Impostazioni di ogni versione', 'Réglages de chaque version'],
  'settings-text': [
    'Cada versión conserva la suya: se guarda en la tarjeta al cambiar y se recupera al volver. Una versión nueva puede empezar con la de la anterior.',
    'Cada versão conserva a sua: guarda-se no cartão ao mudar e recupera-se ao voltar. Uma versão nova pode começar com a da anterior.',
    'Ogni versione conserva le proprie: salvate sulla scheda SD quando cambi, ripristinate quando torni. Una versione nuova può partire da quelle della precedente.',
    'Chaque version garde les siens : enregistrés sur la carte SD quand vous changez, rétablis au retour. Une nouvelle version peut partir de ceux de la précédente.',
  ],
  images: ['Reconocimiento de imágenes', 'Reconhecimento de imagens', 'Riconoscimento delle immagini', 'Reconnaissance des images'],
  'images-text': [
    'Cada fichero se conoce por su contenido: versión real, fecha, origen y si es oficial. Lo que no puede arrancar en tu placa se marca y no se flashea.',
    'Cada ficheiro é conhecido pelo seu conteúdo: versão real, data, origem e se é oficial. O que não pode arrancar na sua placa é marcado e não é gravado.',
    'Ogni file è riconosciuto dal contenuto: versione reale, data, origine e se è ufficiale. Ciò che non può funzionare sulla tua scheda è segnalato e non viene scritto.',
    'Chaque fichier est reconnu par son contenu : version réelle, date, origine et s’il est officiel. Ce qui ne peut pas tourner sur votre carte est signalé et n’est pas écrit.',
  ],
  boards: ['Placas', 'Placas', 'Schede', 'Cartes'],
  'boards-text': [
    'Reconoce la placa por sí solo, con o sin PSRAM, y deja los emuladores configurados para ella.',
    'Reconhece a placa sozinho, com ou sem PSRAM, e deixa os emuladores configurados para ela.',
    'Riconosce la scheda da solo, con o senza PSRAM, e lascia gli emulatori configurati per essa.',
    'Il reconnaît la carte tout seul, avec ou sans PSRAM, et laisse les émulateurs réglés pour elle.',
  ],
  video: ['Vídeo', 'Vídeo', 'Video', 'Vidéo'],
  'video-text': [
    'VGA a 60 y 50 Hz, y CRT a 15 kHz para televisores. El primer arranque prueba los modos hasta que ves la imagen.',
    'VGA a 60 e 50 Hz, e CRT a 15 kHz para televisores. O primeiro arranque experimenta os modos até ver a imagem.',
    'VGA a 60 e 50 Hz, e CRT a 15 kHz per televisori. Il primo avvio prova i modi finché vedi l’immagine.',
    'VGA à 60 et 50 Hz, et CRT à 15 kHz pour téléviseurs. Le premier démarrage essaie les modes jusqu’à ce que l’image apparaisse.',
  ],
  controllers: ['Teclados, joysticks y ratones', 'Teclados, joysticks e ratos', 'Tastiere, joystick e mouse', 'Claviers, joysticks et souris'],
  'controllers-text': [
    'Teclados PS/2 y del ZX Spectrum, joysticks DB9 de Atari y Mega Drive, y ratón PS/2. Todo el menú se maneja solo con un joystick.',
    'Teclados PS/2 e do ZX Spectrum, joysticks DB9 de Atari e Mega Drive, e rato PS/2. Todo o menu funciona só com um joystick.',
    'Tastiere PS/2 e dello ZX Spectrum, joystick DB9 per Atari e Mega Drive, e mouse PS/2. Tutto il menu si usa anche solo con un joystick.',
    'Claviers PS/2 et du ZX Spectrum, joysticks DB9 Atari et Mega Drive, et souris PS/2. Tout le menu s’utilise avec un simple joystick.',
  ],
  bluetooth: ['Bluetooth', 'Bluetooth', 'Bluetooth', 'Bluetooth'],
  'bluetooth-text': [
    'Mandos de Xbox, PlayStation, Switch, Wii, 8BitDo y otros, con su batería. Se emparejan una vez para el loader y los emuladores que tienen Bluetooth.',
    'Comandos de Xbox, PlayStation, Switch, Wii, 8BitDo e outros, com a sua bateria. Emparelham-se uma vez para o loader e os emuladores que têm Bluetooth.',
    'Controller Xbox, PlayStation, Switch, Wii, 8BitDo e altri, con la loro batteria. Si associano una volta per il loader e gli emulatori che hanno il Bluetooth.',
    'Manettes Xbox, PlayStation, Switch, Wii, 8BitDo et autres, avec leur batterie. Appairées une fois pour le loader et les émulateurs qui ont le Bluetooth.',
  ],
  wifi: ['WiFi', 'WiFi', 'WiFi', 'WiFi'],
  'wifi-text': [
    'Una página web para el móvil y el ordenador: sube imágenes, organízalas, arranca una, cambia los logos y los ajustes. Se abre con un código QR.',
    'Uma página web para o telemóvel e o computador: envie imagens, organize-as, arranque uma, mude os logótipos e as definições. Abre-se com um código QR.',
    'Una pagina web per il telefono e il computer: carica immagini, organizzale, avviane una, cambia i loghi e le impostazioni. Si apre con un codice QR.',
    'Une page web pour le téléphone et l’ordinateur : envoyez des images, rangez-les, lancez-en une, changez les logos et les réglages. Un code QR l’ouvre.',
  ],
  online: ['Descargas en línea', 'Transferências em linha', 'Download online', 'Téléchargements en ligne'],
  'online-text': [
    'Busca versiones nuevas de los emuladores y las descarga directamente a la tarjeta, comprobadas, desde la página o desde la placa.',
    'Procura versões novas dos emuladores e descarrega-as diretamente para o cartão, verificadas, a partir da página ou da placa.',
    'Cerca nuove versioni degli emulatori e le scarica direttamente sulla scheda SD, verificate, dalla pagina o dalla scheda.',
    'Il cherche les nouvelles versions des émulateurs et les télécharge directement sur la carte SD, vérifiées, depuis la page ou la carte.',
  ],
  sd: ['Explorador de la tarjeta SD', 'Explorador do cartão SD', 'Esplora la scheda SD', 'Explorateur de la carte SD'],
  'sd-text': [
    'Toda la tarjeta desde el navegador: subir, descargar, renombrar, mover y borrar. Junto a cada juego, los emuladores que lo leen.',
    'Todo o cartão a partir do navegador: enviar, descarregar, mudar o nome, mover e apagar. Junto a cada jogo, os emuladores que o leem.',
    'Tutta la scheda SD dal browser: caricare, scaricare, rinominare, spostare ed eliminare. Accanto a ogni gioco, gli emulatori che lo leggono.',
    'Toute la carte SD depuis le navigateur : envoyer, télécharger, renommer, déplacer et supprimer. À côté de chaque jeu, les émulateurs qui le lisent.',
  ],
  nvs: ['Explorador NVS', 'Explorador NVS', 'Esplora NVS', 'Explorateur NVS'],
  'nvs-text': [
    'La configuración que cada emulador guarda en la flash: verla, cambiarla y comparar dos versiones.',
    'A configuração que cada emulador guarda na flash: vê-la, alterá-la e comparar duas versões.',
    'Le impostazioni che ogni emulatore salva nella flash: vederle, cambiarle e confrontare due versioni.',
    'Les réglages que chaque émulateur garde dans la flash : les voir, les modifier et comparer deux versions.',
  ],
  diag: ['Diagnóstico', 'Diagnóstico', 'Diagnostica', 'Diagnostic'],
  'diag-text': [
    'Memoria y carga del procesador en vivo, capturas de cualquier pantalla, registro en la tarjeta y un informe listo si algo falla.',
    'Memória e carga do processador ao vivo, capturas de qualquer ecrã, registo no cartão e um relatório pronto se algo falhar.',
    'Memoria e carico del processore in tempo reale, schermate di qualsiasi videata, registro sulla scheda SD e un rapporto pronto se qualcosa non va.',
    'Mémoire et charge du processeur en direct, captures de n’importe quel écran, journal sur la carte SD et un rapport prêt en cas de panne.',
  ],
  update: ['Actualizaciones', 'Atualizações', 'Aggiornamenti', 'Mises à jour'],
  'update-text': [
    'Por WiFi, con un fichero o desde la tarjeta. Un corte de luz durante la actualización no deja la placa sin loader.',
    'Por WiFi, com um ficheiro ou a partir do cartão. Um corte de energia durante a atualização não deixa a placa sem loader.',
    'Via WiFi, da un file o dalla scheda SD. Un’interruzione di corrente durante l’aggiornamento non lascia la scheda senza loader.',
    'Par WiFi, avec un fichier ou depuis la carte SD. Une coupure de courant pendant la mise à jour ne laisse pas la carte sans loader.',
  ],
  all: ['La lista completa de características', 'A lista completa de características (em inglês)', 'L’elenco completo delle caratteristiche (in inglese)', 'La liste complète des fonctionnalités (en anglais)'],
  shots: ['Capturas', 'Capturas de ecrã', 'Schermate', 'Captures d’écran'],
  'shot-menu-carousel': ['Vista de carrusel', 'Vista em carrossel', 'Vista a carosello', 'Vue carrousel'],
  'shot-menu-minimal': ['Vista minimalista', 'Vista minimalista', 'Vista minimale', 'Vue minimaliste'],
  'shot-themes': ['Los seis temas', 'Os seis temas', 'I sei temi', 'Les six thèmes'],
  'shot-versions': ['Descargas en línea', 'Transferências em linha', 'Download online', 'Téléchargements en ligne'],
  'shot-help': ['Ayuda en la placa', 'Ajuda na placa', 'Aiuto sulla scheda', 'Aide sur la carte'],
  'shot-video-modes': ['Modos de vídeo', 'Modos de vídeo', 'Modi video', 'Modes vidéo'],
  'shot-bluetooth': ['Bluetooth', 'Bluetooth', 'Bluetooth', 'Bluetooth'],
  'shot-wifi': ['Modo WiFi', 'Modo WiFi', 'Modo WiFi', 'Mode WiFi'],
  'shot-options': ['Opciones', 'Opções', 'Opzioni', 'Options'],
  'shot-web': ['Emuladores, en la página web de la placa', 'Emuladores, na página web da placa', 'Emulatori, nella pagina web della scheda', 'Émulateurs, sur la page web de la carte'],
  'shot-web-sd': ['Explorador de la tarjeta SD', 'Explorador do cartão SD', 'Esplora la scheda SD', 'Explorateur de la carte SD'],
  'shot-web-versions': ['Versiones nuevas', 'Versões novas', 'Nuove versioni', 'Nouvelles versions'],
  'shot-web-nvs': ['Explorador NVS', 'Explorador NVS', 'Esplora NVS', 'Explorateur NVS'],
  supported: ['Placas compatibles', 'Placas compatíveis', 'Schede supportate', 'Cartes prises en charge'],
  code: ['Código fuente', 'Código-fonte', 'Codice sorgente', 'Code source'],
  releases: ['Versiones publicadas', 'Versões publicadas', 'Versioni pubblicate', 'Versions publiées'],
  changes: ['Cambios', 'Alterações', 'Modifiche', 'Changements'],
  roadmap: ['Planes', 'Planos', 'Piani', 'Projets'],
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
