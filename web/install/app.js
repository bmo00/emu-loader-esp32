// Web installer of Emu Loader ESP32: backs up the board, flashes loader-full-<version>.bin and
// restores a backup, from the browser over Web Serial (esptool-js). The images are published at the
// root of the site by .github/workflows/pages.yml, listed in versions.json.
import { ESPLoader, Transport } from './esptool-js/bundle.js';

const T = {
  title: ['web installer', 'instalador web', 'instalador web', 'installatore web', 'installateur web'],
  intro: [
    'Installs Emu Loader ESP32 from the browser on one of the supported boards: Lilygo TTGO VGA32, ESPectrum, ESPectrum+, Olimex ESP32-SBC-FabGL or RobGo-RG+. The board is connected with a USB cable and the four steps below are followed; the computer only needs the driver of the USB chip of the board.',
    'Instala Emu Loader ESP32 desde el navegador en una de las placas compatibles: Lilygo TTGO VGA32, ESPectrum, ESPectrum+, Olimex ESP32-SBC-FabGL o RobGo-RG+. La placa se conecta con un cable USB y se siguen los cuatro pasos siguientes; el ordenador solo necesita el driver del chip USB de la placa.',
    'Instala o Emu Loader ESP32 a partir do navegador numa das placas compatíveis: Lilygo TTGO VGA32, ESPectrum, ESPectrum+, Olimex ESP32-SBC-FabGL ou RobGo-RG+. A placa liga-se com um cabo USB e seguem-se os quatro passos abaixo; o computador só precisa do driver do chip USB da placa.',
    'Installa Emu Loader ESP32 dal browser su una delle schede supportate: Lilygo TTGO VGA32, ESPectrum, ESPectrum+, Olimex ESP32-SBC-FabGL o RobGo-RG+. La scheda si collega con un cavo USB e si seguono i quattro passi qui sotto; il computer richiede solo il driver del chip USB della scheda.',
    'Installe Emu Loader ESP32 depuis le navigateur sur l’une des cartes prises en charge : Lilygo TTGO VGA32, ESPectrum, ESPectrum+, Olimex ESP32-SBC-FabGL ou RobGo-RG+. La carte se branche avec un câble USB et les quatre étapes ci-dessous s’enchaînent ; l’ordinateur n’a besoin que du pilote de la puce USB de la carte.',
  ],
  s1: ['Version', 'Versión', 'Versão', 'Versione', 'Version'],
  tests: [
    'show test versions',
    'mostrar versiones de prueba',
    'mostrar versões de teste',
    'mostra le versioni di prova',
    'afficher les versions de test',
  ],
  notes: ['Release notes', 'Notas de la versión', 'Notas da versão', 'Note di rilascio', 'Notes de version'],
  test: ['test version', 'versión de prueba', 'versão de teste', 'versione di prova', 'version de test'],
  noversions: [
    'No versions published yet.',
    'Todavía no hay versiones publicadas.',
    'Ainda não há versões publicadas.',
    'Non ci sono ancora versioni pubblicate.',
    'Aucune version publiée pour l’instant.',
  ],
  loading: [
    'Loading the versions...',
    'Cargando las versiones...',
    'A carregar as versões...',
    'Caricamento delle versioni...',
    'Chargement des versions...',
  ],
  s2: [
    'Connection of the board over USB',
    'Conexión de la placa por USB',
    'Ligação da placa por USB',
    'Collegamento della scheda via USB',
    'Connexion de la carte par USB',
  ],
  sdout: [
    'The microSD card is out of the board',
    'La tarjeta microSD está fuera de la placa',
    'O cartão microSD está fora da placa',
    'La scheda microSD è fuori dalla scheda',
    'La carte microSD est hors de la carte',
  ],
  sdwhy: [
    'On the TTGO VGA32 and similar boards the microSD card pulls GPIO12 (MTDI) high, a strapping pin that selects the flash voltage at boot: with the card inserted the chip can power the flash at 1.8 V instead of 3.3 V, and the backup, the installation or the restore can fail, or end without errors having written nothing.',
    'En la TTGO VGA32 y placas similares, la microSD fuerza a nivel alto el GPIO12 (MTDI), pin de arranque (strapping) que selecciona la tensión de la flash: con la tarjeta insertada, el chip puede alimentar la flash a 1,8 V en lugar de 3,3 V, y la copia, la instalación o la restauración pueden fallar, o terminar sin errores sin haber escrito nada.',
    'Na TTGO VGA32 e placas semelhantes, o microSD força a nível alto o GPIO12 (MTDI), pino de arranque (strapping) que seleciona a tensão da flash: com o cartão inserido, o chip pode alimentar a flash a 1,8 V em vez de 3,3 V, e a cópia, a instalação ou o restauro podem falhar, ou terminar sem erros sem ter escrito nada.',
    'Sulla TTGO VGA32 e schede simili, la microSD porta a livello alto il GPIO12 (MTDI), pin di strapping che seleziona la tensione della flash all’avvio: con la scheda inserita, il chip può alimentare la flash a 1,8 V invece di 3,3 V, e il backup, l’installazione o il ripristino possono fallire, o terminare senza errori senza aver scritto nulla.',
    'Sur la TTGO VGA32 et les cartes semblables, la microSD force à l’état haut le GPIO12 (MTDI), broche de configuration (strapping) qui sélectionne la tension de la flash au démarrage : avec la carte insérée, la puce peut alimenter la flash en 1,8 V au lieu de 3,3 V, et la sauvegarde, l’installation ou la restauration peuvent échouer, ou se terminer sans erreur sans rien avoir écrit.',
  ],
  sdin: [
    'The flash did not keep the data written (the flash is not empty after erasing it, or the MD5 differs). Check that the microSD card is out of the board, connect again and repeat; if it fails again, choose a lower port speed.',
    'La flash no ha conservado los datos escritos (la flash no queda vacía tras el borrado, o el MD5 es distinto). Comprobar que la microSD está fuera de la placa, volver a conectar y repetir; si vuelve a fallar, elegir una velocidad de puerto menor.',
    'A flash não conservou os dados escritos (a flash não fica vazia após o apagamento, ou o MD5 é diferente). Verificar que o microSD está fora da placa, voltar a ligar e repetir; se voltar a falhar, escolher uma velocidade de porta menor.',
    'La flash non ha conservato i dati scritti (la flash non risulta vuota dopo la cancellazione, o l’MD5 è diverso). Verificare che la microSD sia fuori dalla scheda, ricollegare e ripetere; se fallisce di nuovo, scegliere una velocità della porta inferiore.',
    'La flash n’a pas conservé les données écrites (la flash n’est pas vide après l’effacement, ou le MD5 est différent). Vérifier que la microSD est hors de la carte, reconnecter et recommencer ; en cas de nouvel échec, choisir une vitesse de port inférieure.',
  ],
  baud: ['Port speed', 'Velocidad del puerto', 'Velocidade da porta', 'Velocità della porta', 'Vitesse du port'],
  baudhint: [
    'Used for reading and writing the flash. With long or poor USB cables, or when the board stops answering, a lower speed is more reliable (115200 is the slowest and the safest).',
    'Se usa para leer y escribir la flash. Con cables USB largos o de poca calidad, o si la placa deja de responder, una velocidad menor es más fiable (115200 es la más lenta y la más segura).',
    'Usa-se para ler e escrever a flash. Com cabos USB longos ou de pouca qualidade, ou se a placa deixar de responder, uma velocidade menor é mais fiável (115200 é a mais lenta e a mais segura).',
    'Si usa per leggere e scrivere la flash. Con cavi USB lunghi o di scarsa qualità, o se la scheda smette di rispondere, una velocità inferiore è più affidabile (115200 è la più lenta e la più sicura).',
    'Sert à lire et écrire la flash. Avec des câbles USB longs ou de mauvaise qualité, ou si la carte cesse de répondre, une vitesse inférieure est plus fiable (115200 est la plus lente et la plus sûre).',
  ],
  connect: ['Connect', 'Conectar', 'Ligar', 'Collega', 'Connecter'],
  disconnect: ['Disconnect', 'Desconectar', 'Desligar', 'Scollega', 'Déconnecter'],
  driver: [
    'If the port is not listed, the driver of the USB chip of the board is missing: CH340 (TTGO VGA32 and most boards) or CP210x.',
    'Si el puerto no aparece en la lista, falta el driver del chip USB de la placa: CH340 (TTGO VGA32 y la mayoría) o CP210x.',
    'Se a porta não aparecer na lista, falta o driver do chip USB da placa: CH340 (TTGO VGA32 e a maioria) ou CP210x.',
    'Se la porta non compare nell’elenco, manca il driver del chip USB della scheda: CH340 (TTGO VGA32 e la maggior parte) o CP210x.',
    'Si le port n’apparaît pas dans la liste, il manque le pilote de la puce USB de la carte : CH340 (TTGO VGA32 et la plupart) ou CP210x.',
  ],
  s3: [
    'Backup of the board (recommended)',
    'Copia de seguridad de la placa (recomendado)',
    'Cópia de segurança da placa (recomendado)',
    'Backup della scheda (consigliato)',
    'Sauvegarde de la carte (recommandé)',
  ],
  backup: ['Back up', 'Hacer copia', 'Fazer cópia', 'Esegui backup', 'Sauvegarder'],
  backuphint: [
    'Reads the whole flash (about 2 minutes at 460800) and downloads it as a file; Restore writes it back.',
    'Lee la flash completa (unos 2 minutos a 460800) y la descarga como fichero; Restaurar la vuelve a escribir.',
    'Lê a flash completa (cerca de 2 minutos a 460800) e descarrega-a como ficheiro; Restaurar volta a escrevê-la.',
    'Legge l’intera flash (circa 2 minuti a 460800) e la scarica come file; Ripristina la riscrive.',
    'Lit la flash entière (environ 2 minutes à 460800) et la télécharge sous forme de fichier ; Restaurer la réécrit.',
  ],
  s4: ['Installation', 'Instalación', 'Instalação', 'Installazione', 'Installation'],
  install: ['Install', 'Instalar', 'Instalar', 'Installa', 'Installer'],
  restore: [
    'Restore a backup...',
    'Restaurar una copia...',
    'Restaurar uma cópia...',
    'Ripristina un backup...',
    'Restaurer une sauvegarde...',
  ],
  installhint: [
    'Erases the whole flash and writes the loader (about a minute at 460800).',
    'Borra la flash completa y escribe el loader (alrededor de un minuto a 460800).',
    'Apaga a flash completa e escreve o loader (cerca de um minuto a 460800).',
    'Cancella l’intera flash e scrive il loader (circa un minuto a 460800).',
    'Efface la flash entière et écrit le loader (environ une minute à 460800).',
  ],
  log: ['Details', 'Detalles', 'Detalhes', 'Dettagli', 'Détails'],
  after: [
    'After the installation, the microSD card (FAT32) goes back in the board before switching it on; an empty card is enough, as the loader creates its folders and loader.ini. The emulators are downloaded from the WiFi mode (W key in the menu), which offers the latest versions when the card has none. Other versions can be copied to the card by hand: ',
    'Tras la instalación, la microSD (FAT32) se vuelve a insertar en la placa antes de encenderla; basta una tarjeta vacía, ya que el loader crea sus carpetas y loader.ini. Los emuladores se descargan desde el modo WiFi (tecla W en el menú), que ofrece las últimas versiones si la tarjeta no tiene ninguna. Otras versiones se pueden copiar a mano en la tarjeta: ',
    'Após a instalação, o microSD (FAT32) volta a ser inserido na placa antes de a ligar; basta um cartão vazio, pois o loader cria as suas pastas e o loader.ini. Os emuladores descarregam-se a partir do modo WiFi (tecla W no menu), que oferece as últimas versões se o cartão não tiver nenhuma. Outras versões podem ser copiadas à mão para o cartão: ',
    'Dopo l’installazione, la microSD (FAT32) va reinserita nella scheda prima di accenderla; basta una scheda vuota, perché il loader crea le sue cartelle e loader.ini. Gli emulatori si scaricano dalla modalità WiFi (tasto W nel menu), che propone le ultime versioni se la scheda non ne ha. Altre versioni si possono copiare a mano sulla scheda: ',
    'Après l’installation, la microSD (FAT32) est remise dans la carte avant de l’allumer ; une carte vide suffit, car le loader crée ses dossiers et loader.ini. Les émulateurs se téléchargent depuis le mode WiFi (touche W dans le menu), qui propose les dernières versions si la carte n’en a aucune. D’autres versions peuvent être copiées à la main sur la carte : ',
  ],
  docs: [
    'preparing the card',
    'preparación de la tarjeta',
    'preparação do cartão (em inglês)',
    'preparazione della scheda (in inglese)',
    'préparation de la carte (en anglais)',
  ],
  independent: [
    'Emu Loader ESP32 is an independent project: the author of the emulators neither develops nor supports it. Problems with the loader are reported in the issues of its repository.',
    'Emu Loader ESP32 es un proyecto independiente: el autor de los emuladores no lo desarrolla ni le da soporte. Los problemas con el loader se notifican en las issues de su repositorio.',
    'O Emu Loader ESP32 é um projeto independente: o autor dos emuladores não o desenvolve nem lhe dá suporte. Os problemas com o loader comunicam-se nas issues do seu repositório.',
    'Emu Loader ESP32 è un progetto indipendente: l’autore degli emulatori non lo sviluppa né lo supporta. I problemi con il loader si segnalano nelle issue del suo repository.',
    'Emu Loader ESP32 est un projet indépendant : l’auteur des émulateurs ne le développe pas et n’en assure pas le support. Les problèmes avec le loader se signalent dans les issues de son dépôt.',
  ],
  noserial: [
    'This browser has no Web Serial: the page needs Chrome, Edge or Opera on a computer (Firefox, Safari and mobile browsers do not support it).',
    'Este navegador no tiene Web Serial: la página necesita Chrome, Edge u Opera en un ordenador (Firefox, Safari y los navegadores móviles no lo admiten).',
    'Este navegador não tem Web Serial: a página precisa do Chrome, Edge ou Opera num computador (o Firefox, o Safari e os navegadores móveis não o suportam).',
    'Questo browser non ha Web Serial: la pagina richiede Chrome, Edge o Opera su un computer (Firefox, Safari e i browser mobili non lo supportano).',
    'Ce navigateur n’a pas Web Serial : la page nécessite Chrome, Edge ou Opera sur un ordinateur (Firefox, Safari et les navigateurs mobiles ne le prennent pas en charge).',
  ],
  connecting: [
    'Connecting... if the board does not answer, hold its BOOT button (GPIO0 low) while connecting.',
    'Conectando... si la placa no responde, mantener pulsado su botón BOOT (GPIO0 a nivel bajo) durante la conexión.',
    'A ligar... se a placa não responder, manter premido o botão BOOT (GPIO0 a nível baixo) durante a ligação.',
    'Connessione... se la scheda non risponde, tenere premuto il pulsante BOOT (GPIO0 a livello basso) durante la connessione.',
    'Connexion... si la carte ne répond pas, maintenir le bouton BOOT (GPIO0 à l’état bas) pendant la connexion.',
  ],
  connected: ['Connected', 'Conectada', 'Ligada', 'Collegata', 'Connectée'],
  notesp32: [
    'The chip is %1, not an ESP32: this loader is for ESP32 boards with VGA.',
    'El chip es %1, no un ESP32: este loader es para placas ESP32 con VGA.',
    'O chip é %1, não um ESP32: este loader é para placas ESP32 com VGA.',
    'Il chip è %1, non un ESP32: questo loader è per schede ESP32 con VGA.',
    'La puce est %1, pas un ESP32 : ce loader est destiné aux cartes ESP32 avec VGA.',
  ],
  small: [
    'The flash has %1 MB: the loader needs 4 MB.',
    'La flash tiene %1 MB: el loader necesita 4 MB.',
    'A flash tem %1 MB: o loader precisa de 4 MB.',
    'La flash ha %1 MB: il loader ne richiede 4 MB.',
    'La flash a %1 Mo : le loader a besoin de 4 Mo.',
  ],
  reading: [
    'Reading the flash...',
    'Leyendo la flash...',
    'A ler a flash...',
    'Lettura della flash...',
    'Lecture de la flash...',
  ],
  saved: [
    'Backup saved: %1',
    'Copia guardada: %1',
    'Cópia guardada: %1',
    'Backup salvato: %1',
    'Sauvegarde enregistrée : %1',
  ],
  downloading: [
    'Downloading %1...',
    'Descargando %1...',
    'A descarregar %1...',
    'Download di %1...',
    'Téléchargement de %1...',
  ],
  badsum: [
    'The downloaded file does not match the published one (SHA-256). Retry the installation.',
    'El fichero descargado no coincide con el publicado (SHA-256). Repetir la instalación.',
    'O ficheiro descarregado não coincide com o publicado (SHA-256). Repetir a instalação.',
    'Il file scaricato non corrisponde a quello pubblicato (SHA-256). Ripetere l’installazione.',
    'Le fichier téléchargé ne correspond pas à celui publié (SHA-256). Relancer l’installation.',
  ],
  erasing: [
    'Erasing the flash...',
    'Borrando la flash...',
    'A apagar a flash...',
    'Cancellazione della flash...',
    'Effacement de la flash...',
  ],
  writing: ['Writing...', 'Escribiendo...', 'A escrever...', 'Scrittura...', 'Écriture...'],
  done: [
    'Done: the board restarts with Emu Loader ESP32 %1.',
    'Completado: la placa se reinicia con Emu Loader ESP32 %1.',
    'Concluído: a placa reinicia com o Emu Loader ESP32 %1.',
    'Completato: la scheda si riavvia con Emu Loader ESP32 %1.',
    'Terminé : la carte redémarre avec Emu Loader ESP32 %1.',
  ],
  restored: [
    'Backup restored: the board restarts with its previous contents.',
    'Copia restaurada: la placa se reinicia con su contenido anterior.',
    'Cópia restaurada: a placa reinicia com o conteúdo anterior.',
    'Backup ripristinato: la scheda si riavvia con il contenuto precedente.',
    'Sauvegarde restaurée : la carte redémarre avec son contenu précédent.',
  ],
  toobig: [
    'The file is larger than the flash of the board.',
    'El fichero es mayor que la flash de la placa.',
    'O ficheiro é maior do que a flash da placa.',
    'Il file è più grande della flash della scheda.',
    'Le fichier est plus grand que la flash de la carte.',
  ],
  sureinstall: [
    'The whole flash of the board will be erased and Emu Loader ESP32 %1 written. Without a backup, its current contents are lost. Continue?',
    'Se borrará la flash completa de la placa y se escribirá Emu Loader ESP32 %1. Sin una copia de seguridad, el contenido actual se pierde. ¿Continuar?',
    'Toda a flash da placa será apagada e será escrito o Emu Loader ESP32 %1. Sem uma cópia de segurança, o conteúdo atual perde-se. Continuar?',
    'L’intera flash della scheda verrà cancellata e verrà scritto Emu Loader ESP32 %1. Senza un backup, il contenuto attuale andrà perso. Continuare?',
    'Toute la flash de la carte sera effacée et Emu Loader ESP32 %1 sera écrit. Sans sauvegarde, son contenu actuel est perdu. Continuer ?',
  ],
  surerestore: [
    'The whole flash of the board will be erased and %1 written. Continue?',
    'Se borrará la flash completa de la placa y se escribirá %1. ¿Continuar?',
    'Toda a flash da placa será apagada e será escrito %1. Continuar?',
    'L’intera flash della scheda verrà cancellata e verrà scritto %1. Continuare?',
    'Toute la flash de la carte sera effacée et %1 sera écrit. Continuer ?',
  ],
  yes: ['Continue', 'Continuar', 'Continuar', 'Continua', 'Continuer'],
  no: ['Cancel', 'Cancelar', 'Cancelar', 'Annulla', 'Annuler'],
  error: ['Error: %1', 'Error: %1', 'Erro: %1', 'Errore: %1', 'Erreur : %1'],
  lost: [
    'The board stopped answering. Check the cable and connect again, or choose a lower port speed.',
    'La placa ha dejado de responder. Comprobar el cable y volver a conectar, o elegir una velocidad de puerto menor.',
    'A placa deixou de responder. Verificar o cabo e voltar a ligar, ou escolher uma velocidade de porta menor.',
    'La scheda ha smesso di rispondere. Controllare il cavo e ricollegare, o scegliere una velocità della porta inferiore.',
    'La carte ne répond plus. Vérifier le câble et reconnecter, ou choisir une vitesse de port inférieure.',
  ],
};
// Words of a text that link to a page: put in place of the word by texts()
const LINKS = {
  independent: {
    issues: 'https://github.com/bmo00/emu-loader-esp32/issues',
    issue: 'https://github.com/bmo00/emu-loader-esp32/issues',
  },
  driver: {
    CH340: 'https://www.wch-ic.com/downloads/CH341SER_ZIP.html',
    CP210x: 'https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers',
  },
};

const LANGS = ['en', 'es', 'pt', 'it', 'fr'];
let lang = LANGS.indexOf(localStorage.getItem('lang') || (navigator.language || 'en').slice(0, 2));
if (lang < 0) lang = 0;
const tr = (k, ...a) => (T[k] ? T[k][lang] : k).replace(/%(\d)/g, (m, n) => a[n - 1]);
const $ = id => document.getElementById(id);

let versions = null,
  transport = null,
  loader = null,
  flashBytes = 0,
  mac = '',
  busy = false;

function texts() {
  document.documentElement.lang = LANGS[lang];
  document.querySelectorAll('[data-t]').forEach(e => {
    const text = tr(e.dataset.t),
      links = LINKS[e.dataset.t];
    e.textContent = '';
    if (!links) return e.append(text);
    // the text in pieces, each linked word as a link that opens apart
    const words = Object.keys(links).sort((a, b) => b.length - a.length); // "issues" before "issue"
    for (const piece of text.split(new RegExp(`(${words.join('|')})`))) {
      if (!links[piece]) {
        e.append(piece);
        continue;
      }
      const a = document.createElement('a');
      a.href = links[piece];
      a.target = '_blank';
      a.rel = 'noopener';
      a.textContent = piece;
      e.append(a);
    }
  });
  $('lang').value = LANGS[lang];
  const a = document.createElement('a');
  a.href = `https://github.com/bmo00/emu-loader-esp32/blob/main/docs/${lang === 1 ? 'es' : 'en'}/sd-card.md`;
  a.textContent = tr('docs');
  document.querySelector('[data-t=after]').append(a);
  if (!('serial' in navigator)) {
    $('banner').textContent = tr('noserial');
    $('banner').classList.add('on');
  }
  fillVersions();
  if (loader) showBoard();
}

// ---- versions published next to the page
function shown() {
  return (versions || []).filter(v => $('tests').checked || !v.prerelease);
}
function fillVersions() {
  const sel = $('version'),
    keep = sel.value;
  sel.textContent = '';
  const list = shown();
  for (const v of list) {
    const o = document.createElement('option');
    o.value = v.tag;
    o.textContent = `${v.version}${v.prerelease ? ' (' + tr('test') + ')' : ''} - ${v.date}`;
    sel.append(o);
  }
  if (list.some(v => v.tag === keep)) sel.value = keep;
  if (!list.length) {
    const o = document.createElement('option');
    o.textContent = tr(versions ? 'noversions' : 'loading');
    sel.append(o);
  }
  notes();
  buttons();
}
function chosen() {
  return (versions || []).find(v => v.tag === $('version').value);
}
function notes() {
  const v = chosen(),
    p = $('notes');
  p.textContent = '';
  if (!v) return;
  const a = document.createElement('a');
  a.href = `https://github.com/bmo00/emu-loader-esp32/releases/tag/${v.tag}`;
  a.target = '_blank';
  a.textContent = tr('notes') + ' ' + v.version;
  p.append(a);
}

// ---- state on the page
const logBox = () => $('log');
const terminal = {
  clean() {
    logBox().textContent = '';
  },
  writeLine(d) {
    logBox().textContent += d + '\n';
    logBox().scrollTop = 1e9;
  },
  write(d) {
    logBox().textContent += d;
    logBox().scrollTop = 1e9;
  },
};
function state(text, cls = '') {
  const s = $('state');
  s.textContent = text;
  s.className = cls;
}
function progress(done, total) {
  const b = $('bar');
  b.hidden = total === null;
  if (total) b.value = Math.round((done * 100) / total);
}
function buttons() {
  const sdOut = $('sdout').checked; // the card in the board spoils what is read and written
  const on = !!loader && !busy && sdOut;
  $('connect').hidden = !!loader;
  $('disconnect').hidden = !loader;
  $('connect').disabled = busy || !('serial' in navigator) || !sdOut;
  $('disconnect').disabled = busy;
  $('backup').disabled = !on;
  $('install').disabled = !on || !chosen();
  $('restore').disabled = !on;
  $('version').disabled = busy;
  $('baud').disabled = busy || !!loader; // the speed is set when connecting
}
function ask(text) {
  return new Promise(resolve => {
    const d = $('ask');
    $('askText').textContent = text;
    $('askYes').textContent = tr('yes');
    $('askNo').textContent = tr('no');
    $('askYes').onclick = () => {
      d.close();
      resolve(true);
    };
    $('askNo').onclick = () => {
      d.close();
      resolve(false);
    };
    d.oncancel = () => resolve(false);
    d.showModal();
  });
}
async function job(fn) {
  busy = true;
  buttons();
  try {
    await fn();
  } catch (e) {
    terminal.writeLine(String((e && e.stack) || e));
    state(tr('error', (e && e.message) || e), 'bad');
    if (/disconnect|lost|closed|NetworkError|break/i.test(String(e))) await drop();
  } finally {
    busy = false;
    progress(0, null);
    buttons();
  }
}

// ---- the board
function showBoard() {
  const chip = (loader.chip && loader.chip.CHIP_NAME) || '?';
  $('board').innerHTML = '';
  $('board').className = '';
  $('board').textContent = `${tr('connected')}: ${chip}${mac ? ' · ' + mac : ''} · flash ${flashBytes / 1048576} MB`;
}
async function connect() {
  const port = await navigator.serial.requestPort();
  await job(async () => {
    state(tr('connecting'));
    transport = new Transport(port, false);
    loader = new ESPLoader({ transport, baudrate: Number($('baud').value), romBaudrate: 115200, terminal });
    await loader.main();
    const chip = (loader.chip && loader.chip.CHIP_NAME) || '';
    if (chip !== 'ESP32') {
      const name = chip || '?';
      await drop();
      throw new Error(tr('notesp32', name));
    }
    try {
      mac = await loader.chip.readMac(loader);
    } catch (e) {
      mac = '';
    }
    const id = await loader.readFlashId();
    const code = (id >> 16) & 0xff;
    flashBytes = code >= 0x12 && code <= 0x19 ? 1 << code : 4 * 1048576;
    if (flashBytes < 4 * 1048576) {
      const mb = flashBytes / 1048576;
      await drop();
      throw new Error(tr('small', mb));
    }
    try {
      terminal.writeLine(`Flash status 0x${hex4(await flashStatus())}`); // block protection, if any
    } catch (e) {
      terminal.writeLine(`Flash status: ${e.message}`);
    }
    showBoard();
    state('');
  });
}
async function drop() {
  try {
    if (transport) await transport.disconnect();
  } catch (e) {
    /* already gone */
  }
  transport = null;
  loader = null;
  mac = '';
  flashBytes = 0;
  $('board').textContent = '';
  buttons();
}
async function restart() {
  try {
    await loader.after('hard_reset');
  } catch (e) {
    /* the board restarts anyway */
  }
  await drop();
}

async function backup() {
  await job(async () => {
    state(tr('reading'));
    const data = await loader.readFlash(0, flashBytes, (packet, done, total) => progress(done, total));
    const name = `backup-${(mac || 'esp32').replace(/:/g, '')}-${new Date().toISOString().slice(0, 10)}.bin`;
    const a = document.createElement('a');
    a.href = URL.createObjectURL(new Blob([data], { type: 'application/octet-stream' }));
    a.download = name;
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href), 60000);
    state(tr('saved', name), 'ok');
  });
}

async function sha256hex(data) {
  const d = new Uint8Array(await crypto.subtle.digest('SHA-256', data));
  return [...d].map(b => b.toString(16).padStart(2, '0')).join('');
}

// ---- status register of the flash (SR1, SR2): block protection bits BP0-BP4 (SR1 2-6), SRP0 (SR1 7),
// CMP (SR2 6). With any of them set the chip ignores Chip Erase and ends at once; esptool clears them
// before writing (WREN + WRSR, as its write_status), keeping QE (SR2 1), which QIO flash needs.
const NONE = new Uint8Array(0);
const PROTECTED = 0x7c | 0x80 | (0x40 << 8);
async function flashStatus() {
  const sr1 = await loader.runSpiflashCommand(0x05, NONE, 8);
  const sr2 = await loader.runSpiflashCommand(0x35, NONE, 8);
  return ((sr2 & 0xff) << 8) | (sr1 & 0xff);
}
async function unprotect() {
  const old = await flashStatus();
  const value = old & ~PROTECTED;
  for (const [cmd, data] of [
    [0x01, new Uint8Array([value & 0xff, value >> 8])], // 16-bit WRSR
    [0x01, new Uint8Array([value & 0xff])], // SR1 alone
    [0x31, new Uint8Array([value >> 8])], // SR2 alone, on chips with WRSR2
  ]) {
    await loader.runSpiflashCommand(0x06, NONE, 0); // WREN
    await loader.runSpiflashCommand(cmd, data, 0);
    for (let i = 0; i < 100 && (await loader.runSpiflashCommand(0x05, NONE, 8)) & 1; i++) await sleep(10);
  }
  await loader.runSpiflashCommand(0x04, NONE, 0); // WRDI
  const now = await flashStatus();
  terminal.writeLine(`Flash status 0x${hex4(old)} -> 0x${hex4(now)} (protection cleared: ${!(now & PROTECTED)})`);
  return !(now & PROTECTED);
}
const hex4 = n => n.toString(16).padStart(4, '0');
// the status register is a help: a board that does not answer to it is written as before
async function quietly(fn) {
  try {
    return await fn();
  } catch (e) {
    terminal.writeLine(`Flash status: ${e.message}`);
    return 0;
  }
}
const sleep = ms => new Promise(r => setTimeout(r, ms));

// whole flash: protection cleared if set, erased, then written at 0 and checked (MD5 computed by the
// chip). The time a Chip Erase takes says nothing (a flash almost empty is erased in half a second), so
// after it the chip computes the MD5 of the whole flash, compared with that of an empty one (all 0xFF):
// one command and a short answer, no read of the flash over the port. If it is not empty the erase was
// ignored, the protection is cleared and it is tried once more. The MD5 at the end tells a write that
// did not take (the microSD card in the board).
async function erased() {
  const empty = md5hex(new Uint8Array(flashBytes).fill(0xff));
  let md5 = String(await loader.flashMd5sum(0, flashBytes)).toLowerCase();
  // the ROM (no stub) answers the MD5 as text, which esptool-js gives as the hex of its characters
  if (md5.length === 64) md5 = md5.replace(/../g, h => String.fromCharCode(parseInt(h, 16)));
  if (md5 !== empty) terminal.writeLine(`The flash is not empty: MD5 ${md5}`);
  return md5 === empty;
}
async function erase() {
  await loader.eraseFlash();
  return erased();
}
async function write(data, done) {
  state(tr('erasing'));
  progress(0, 1);
  if ((await quietly(flashStatus)) & PROTECTED) await quietly(unprotect);
  if (!(await erase())) {
    terminal.writeLine('The flash is not empty after Chip Erase: clearing its protection and erasing again');
    await quietly(unprotect);
    if (!(await erase())) throw new Error(tr('sdin'));
  }
  state(tr('writing'));
  try {
    await loader.writeFlash({
      fileArray: [{ data, address: 0 }],
      flashMode: 'keep',
      flashFreq: 'keep',
      flashSize: 'keep',
      eraseAll: false,
      compress: true,
      reportProgress: (i, written, total) => progress(written, total),
      calculateMD5Hash: md5hex,
    });
  } catch (e) {
    throw /md5/i.test(String(e && e.message)) ? new Error(tr('sdin')) : e;
  }
  state(done, 'ok');
  await restart();
}

async function install() {
  const v = chosen();
  if (!v || !(await ask(tr('sureinstall', v.version)))) return;
  await job(async () => {
    state(tr('downloading', v.file.split('/').pop()));
    const r = await fetch(`../${v.file}`, { cache: 'no-store' });
    if (!r.ok) throw new Error(`${v.file}: HTTP ${r.status}`);
    const data = new Uint8Array(await r.arrayBuffer());
    if (data.length !== v.size || (await sha256hex(data)) !== v.sha256) throw new Error(tr('badsum'));
    await write(data, tr('done', v.version));
  });
}

async function restore(file) {
  if (!file) return;
  if (file.size > flashBytes) {
    state(tr('toobig'), 'bad');
    return;
  }
  if (!(await ask(tr('surerestore', file.name)))) return;
  await job(async () => {
    const data = new Uint8Array(await file.arrayBuffer());
    await write(data, tr('restored'));
  });
}

// ---- MD5 (RFC 1321), for esptool-js to check what was written
function md5hex(bytes) {
  const S = [7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21];
  const K = new Uint32Array(64);
  for (let i = 0; i < 64; i++) K[i] = Math.floor(Math.abs(Math.sin(i + 1)) * 4294967296);
  const n = bytes.length,
    size = (((n + 8) >>> 6) + 1) << 6;
  const buf = new Uint8Array(size);
  buf.set(bytes);
  buf[n] = 0x80;
  const view = new DataView(buf.buffer);
  view.setUint32(size - 8, (n << 3) >>> 0, true);
  view.setUint32(size - 4, Math.floor(n / 536870912), true);
  let a0 = 0x67452301,
    b0 = 0xefcdab89,
    c0 = 0x98badcfe,
    d0 = 0x10325476;
  const M = new Uint32Array(16);
  for (let off = 0; off < size; off += 64) {
    for (let j = 0; j < 16; j++) M[j] = view.getUint32(off + j * 4, true);
    let A = a0,
      B = b0,
      C = c0,
      D = d0;
    for (let i = 0; i < 64; i++) {
      let F, g;
      if (i < 16) {
        F = (B & C) | (~B & D);
        g = i;
      } else if (i < 32) {
        F = (D & B) | (~D & C);
        g = (5 * i + 1) % 16;
      } else if (i < 48) {
        F = B ^ C ^ D;
        g = (3 * i + 5) % 16;
      } else {
        F = C ^ (B | ~D);
        g = (7 * i) % 16;
      }
      F = (F + A + K[i] + M[g]) >>> 0;
      A = D;
      D = C;
      C = B;
      const s = S[(i >> 4) * 4 + (i & 3)];
      B = (B + ((F << s) | (F >>> (32 - s)))) >>> 0;
    }
    a0 = (a0 + A) >>> 0;
    b0 = (b0 + B) >>> 0;
    c0 = (c0 + C) >>> 0;
    d0 = (d0 + D) >>> 0;
  }
  return [a0, b0, c0, d0]
    .map(w => [0, 8, 16, 24].map(s => ((w >>> s) & 0xff).toString(16).padStart(2, '0')).join(''))
    .join('');
}

// ---- start
$('lang').onchange = () => {
  lang = LANGS.indexOf($('lang').value);
  localStorage.setItem('lang', LANGS[lang]);
  texts();
};
$('tests').onchange = fillVersions;
// port speed: the typical ones of esptool; 460800 by default, the last one chosen kept
const BAUDS = [115200, 230400, 460800, 921600];
for (const b of BAUDS) {
  const o = document.createElement('option');
  o.value = String(b);
  o.textContent = String(b);
  $('baud').append(o);
}
$('baud').value = BAUDS.includes(Number(localStorage.getItem('baud'))) ? localStorage.getItem('baud') : '460800';
$('baud').onchange = () => localStorage.setItem('baud', $('baud').value);
$('sdout').onchange = buttons;
$('version').onchange = () => {
  notes();
  buttons();
};
$('connect').onclick = () =>
  connect().catch(e => {
    if (e.name !== 'NotFoundError') state(tr('error', e.message), 'bad');
  });
$('disconnect').onclick = () => job(drop);
$('backup').onclick = backup;
$('install').onclick = install;
$('restore').onclick = () => $('restorefile').click();
$('restorefile').onchange = () => {
  const f = $('restorefile').files[0];
  $('restorefile').value = '';
  restore(f);
};
if ('serial' in navigator)
  navigator.serial.addEventListener('disconnect', () => {
    if (loader) {
      drop();
      state(tr('lost'), 'bad');
    }
  });
window.md5hex = md5hex; // checked by tools/installer_preview.js

texts();
fetch('../versions.json', { cache: 'no-store' })
  .then(r => (r.ok ? r.json() : []))
  .catch(() => [])
  .then(list => {
    versions = (list || []).sort((a, b) => (b.date || '').localeCompare(a.date || ''));
    if (!versions.some(v => !v.prerelease) && versions.length) $('tests').checked = true;
    $('tests').closest('label').hidden = !versions.some(v => v.prerelease);
    fillVersions();
  });
