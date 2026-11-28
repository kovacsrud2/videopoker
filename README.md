# Video Póker – Jacks or Better (C++)

Grafikus video póker Windows 10-re (**videopoker.exe**) és Linuxra (X11),
a repóban található `cards/` kártyaképekkel.
A Jacks or Better szabályai szerint **csak a J pár vagy annál jobb kombináció nyer**.

![Névbekérés](docs/screenshots/01-nev-bekeres.jpg)

## Windows 10 – a legegyszerűbb út

A program natív Windows-alkalmazásként is fut, **nincs szükség WSL-re, X
szerverre vagy bármilyen futtatókörnyezetre** – csak egy `.exe` és a `cards/`
mappa kell mellette.

### 1. telepíts egy C++ fordítót (MinGW-w64)

PowerShellben:

```powershell
winget install -e --id BrechtSanders.WinLibs.POSIX.UCRT
```

(Alternatíva: [MSYS2](https://www.msys2.org/) → `pacman -S mingw-w64-x86_64-gcc`,
vagy a [winlibs.com](https://winlibs.com/) GCC+MinGW csomagja. Visual Studio is
jó, de a legegyszerűbb a fenti.)

### 2a. Code::Blocks-szal (kényelmes)

A repóban van kész Code::Blocks projekt: **`videopoker.cbp`**.

1. Code::Blocks → `File → Open…` → `videopoker.cbp`
2. `Build → Build and run` (**F9**)

Az eredmény: **`bin\Release\videopoker.exe` — egyetlen fájl**, a kártyaképek
bele vannak ágyazva (erőforrásként). Nem kell mellé `cards\` mappa, sem külön
DLL: csak ezt az egy exe-t másold/indítsd.

> A képeket a projekt build után a `build_cards_resource.bat` post-build lépés
> ágyazza be. Ha mégis hiányozna, futtasd a projekt mappájában:
> `build_cards_resource.bat Release` (illetve `Debug`).

A projekt a MinGW 64 bites fordítót használja (Code::Blocks alapértelmezés).
Ha 32 bites MinGW-d van, vagy más helyen: `Settings → Compiler… → Toolchain
executables` → állítsd be a saját MinGW mappáját. A kód 32 és 64 biten is
fordul; a `win32_main.cpp` mindkét belépési pontot (`wWinMain`/`WinMain`)
tartalmazza, így a Code::Blocks alap- és „GUI application” sablonjával is linkel.

### 2b. Parancssorból

```powershell
git clone -b arena/e8f032da-videopoker https://github.com/kovacsrud2/videopoker.git
cd videopoker
powershell -ExecutionPolicy Bypass -File build_win.ps1
```

Vagy parancssorból: `build_win.bat`.

A kész program: **`dist\videopoker.exe`** — egyetlen fájl, a kártyaképekkel
együtt. Indítás: `dist\videopoker.exe` (dupla kattintás is jó). Sem `cards/`
mappa, sem DLL nem kell mellé.

A csomagoláshoz Python 3 szükséges (a `tools/pack_cards.py` fűzi a képeket a
DLL végére). Ha nincs, a script jelzi; telepítés:
`winget install -e --id Python.Python.3.12`.

Az egyenlegek helye: `%APPDATA%\VideoPoker\scores.txt`.

> Ha a Windows „megvédte a számítógépet” figyelmeztetést mutat az exe-nél, az a
> saját gépen fordított, aláíratlan programnál normális: *További információ →
> Futtatás mindenképp*.

### Ha az exe önálló indításakor hiányzó DLL-t jelez

Jellemző hibaüzenet: *„A program nem indítható, mert a számítógépről hiányzik a
libgcc_s_seh-1.dll”* — miközben a Code::Blocksból indítva minden rendben van.

Ennek oka, hogy a Code::Blocks a saját MinGW `bin` mappáját teszi a PATH-ba, így
a DLL-eket ott találja meg; dupla kattintással viszont nincs, aki megkeresse.

**A megoldás a statikus linkelés**: a `videopoker.cbp` Debug és Release célja is
tartalmazza a `-static -static-libgcc -static-libstdc++` kapcsolókat (a
`build_win.ps1` / `build_win.bat` szintén), így az exe nem igényel külső DLL-t.

1. Nyisd meg újra a projektet (a régi `.cbp`-t a `git pull` frissíti), majd
   **Ctrl+F11** (Rebuild) — a régi exe-t teljesen újraépíti. Fontos a *Rebuild*,
   mert a sima *Build* nem linkel újra, ha az objektumfájlok már készen vannak.
2. Ezután a `bin\Debug\videopoker.exe` (és a `bin\Release\`) önmagában is fut.

Ha valamiért mégsem: a repóban van egy ellenőrző/másoló script:

```powershell
powershell -ExecutionPolicy Bypass -File check_dlls.ps1
```

Kiírja, mely DLL-eket igényli az exe, és ha megtalálja a MinGW mappát, a
hiányzókat az exe mellé másolja (gyors kerülőút; a statikus build a tiszta
megoldás).

### A kártyaképek: az exe-be ágyazva

A kártyaképek nem külön mappában és nem külön DLL-ben, hanem **magában a
`videopoker.exe`-ben** vannak, `RCDATA` erőforrásként (a `cards.rc` + `cards.blob`
párt a `tools/pack_cards.py` generálja, a `windres` fordítja). A DLL-nek van
verzióinformációja is. Ennek előnyei:

* **egyetlen fájl** a játék — nincs mit elfelejteni mellé másolni;
* nincs külön DLL, amit a vírusirtó karanténba tehetne;
* a beágyazott adat a szokásos helyen van (erőforrás-szekció), nem a fájl
  végére fűzve — így a heurisztikus vírusirtók sem jeleznek.

A kártyaképek cseréje: tedd az új PNG-ket a `cards/` mappába, majd

```powershell
build_cards_resource.bat Release
```

Kézzel ugyanez:

```powershell
python tools\pack_cards.py --app
windres -I videopoker_cards_dll videopoker_cards_dll\cards.rc videopoker_cards_dll\cards_res.o
g++ -std=c++17 -O2 -municode -Isrc src\win32_main.cpp src\app_host.cpp src\ui.cpp ^
    src\game.cpp src\canvas.cpp src\image.cpp src\cards_loader.cpp ^
    videopoker_cards_dll\cards_res.o -o videopoker.exe ^
    -static -static-libgcc -static-libstdc++ -lgdi32 -luser32 -lkernel32
```

> **Vírusirtó jelzés?** Ha a Bitdefender (vagy más) a **korábbi** külön
> `videopoker_cards.dll`-t karanténba tette: arra már nincs szükség — töröld a
> `bin\Debug` mappát (vagy a régi DLL-t), majd **Ctrl+F11** (Rebuild). Az új
> build csak egy `videopoker.exe`-t készít, abban vannak a képek. Ha az
> antivírus a friss exe-et is jelzi, tedd kivételbe a `bin\` mappát — a program
> saját gépen fordult, nincs benne hálózat és rejtett viselkedés.

## Linux – fordítás és futtatás

```bash
make          # -> build/videopoker
./build/videopoker
```

vagy egy lépésben: `make run`

**Követelmények:** C++17-as fordító (g++/clang++), `make`, és egy X11-es grafikus
környezet (X11 vagy Wayland XWayland-del).

**Nincs külső függőség:** a Windows-os változat csak a Windows rendszerkönyvtárait
(GDI, user32) használja, a Linux-os csak az X11 futásidejű könyvtárát
(`libX11.so.6`) – nincs szükség SDL-re, GTK-ra, Qt-ra, sem X11 fejlesztői
csomagra, sem külső kép-, illetve font-könyvtárra:

* a PNG-ket saját dekóder olvassa (saját inflate implementáció, zlib nélkül),
* a szövegek saját beépített bitmap-fonttal jelennek meg (a magyar ékezetes
  karakterekkel együtt),
* a felület szoftveresen renderelődik egy pixel-pufferbe, amit az X11 jelenít meg.

A `make` automatikusan felismeri, hogy a `libX11.so` link könyvtár elérhető-e, és ha
nem (csak a verziózott `libX11.so.6` van a gépen), akkor azt linkeli.

A kártyaképeket a program a munkakönyvtárban, a futtatható fájl mellett, illetve a
szülőkönyvtárban keresi (`cards/`), így a `build/`-ből is elindítható:

```bash
cd build && ./videopoker
```

## Játékmenet

1. **Név megadása.** A játék induláskor bekéri a játékos nevét (Enter vagy a
   „JÁTÉK INDÍTÁSA” gomb). Az első játék 5 000 Ft-tal indul.
2. **Tét megadása.** A tét a `–` / `+` gombokkal, az `100` / `500` / `1 000` /
   `MAX` előbeállításokkal, vagy az összegre kattintva, közvetlen beírással
   állítható. **A tét soha nem lehet nagyobb az egyenlegnél** (a program a
   nagyobb összeget az egyenlegre csökkenti, illetve hibaüzenetet ad).
   A tétet az osztás pillanatában levonja a játék, a nyeremény csak a „FELÍR”
   gombbal kerül vissza az egyenlegre.
3. **Első osztás.** Öt lap jelenik meg. Minden lap alatt egy gomb van:
   rákattintva (vagy a kártyára kattintva, illetve az `1`–`5` billentyűkkel)
   a lap **TARTVA** állapotba kerül – ez a lap a második osztásnál nem változik.
   A TARTVA gombok aranyszínűen pulzálnak.
4. **Csere.** Az „OSZT” gomb ekkor „CSERE” felirattá válik: a nem tartott lapokat
   új lapokra cseréli, majd kiértékeli a kézit.
5. **Kiértékelés.** A nyerő kombináció neve és a nyeremény a kártyák alatti
   sávban, a kifizetési táblában pedig az aktuális sor kiemelve jelenik meg.
   A lenti gomb ekkor **KÖVETKEZŐ** (nyeremény nélkül) vagy **ÚJ OSZTÁS**
   (sikertelen duplázás után) felirattal aktív — ezzel (vagy Enterrel) indul a
   következő kör.
6. **Duplázás.** Ha van nyeremény, a lapok alatti duplázó sávban egy kártya,
   valamint a **PIROS** és **FEKETE** gombok jelennek meg, és **villognak**
   (pulzáló arany kerettel). A tippre a program egy **külön, frissen összekevert
   pakliból** húz egy lapot:
   * piros lap (káró/szív) és „PIROS” tipp → a nyeremény a duplájára nő,
   * fekete lap (treff/pikk) és „FEKETE” tipp → a nyeremény a duplájára nő,
   * rossz tipp → a duplázás véget ér, a nyeremény elvész.
7. **Felír.** A duplázás (sikeres vagy sikertelen) után, illetve közvetlenül a
   kiértékelés után a **FELÍR** gombbal kerül a nyeremény az egyenlegre. Ezzel a
   duplázási lehetőség lezárul, és csak a következő nyerő kéznél nyílik meg újra.
8. **Mentés.** Minden játék után a program menti az egyenleget név szerint
   (Windows: `%APPDATA%\VideoPoker\scores.txt`, Linux:
   `~/.local/share/videopoker/scores.txt`). Ha ez nem írható, a munkakönyvtárban
   lévő `videopoker_scores.txt` fájlt használja. A fájl **titkosított és
   pecsételt** – lásd a „A mentésfájlok védelme” című részt.
9. **Folytatás kilépés után.** A program kilépéskor (és minden állapotváltozásnál)
   elmenti a félbeszakított játékot a mentési mappa `scores.session` fájljába:
   nevet, fázist, egyenleget, tétet, lapokat, a TARTVA jelöléseket, a nyereményt,
   a duplázó kártyát és a paklik állapotát (szintén titkosított, pecsételt
   formában). A következő indításkor **ott folytatod,
   ahol abbahagytad** (az ablak címe ekkor „(folytatás)”-ra vált), és a csere sem
   hozhat ismétlődő lapot. Ha a játékos az „ÚJ JÁTÉKOS” gombot választja, vagy
   csődbe kerül, a félbeszakított játék törlődik.
10. **Csőd.** Ha a játékos minden pénzét elveszti, a játék véget ér, és **ezzel a
   névvel többé nem lehet játszani** (a program ezt a nevet 0 egyenleggel tartja
   nyilván, és elutasítja a belépést). **Új névvel** viszont újra lehet kezdeni,
   5 000 Ft-tal.

## A mentésfájlok védelme

A két mentésfájl **nem olvasható szöveg**, hanem bináris, titkosított és
pecsételt formátum (a `src/secure_store.h` állítja elő, header-only):

| Fájl | Tartalom |
|---|---|
| `scores.txt` (illetve tartalék helyen `videopoker_scores.txt`) | a játékosok neve és egyenlege |
| `scores.session` (illetve `videopoker_session.txt`) | a félbeszakított játék állapota |

* Az elején a `VPK1` azonosító, utána 16 bájt véletlen IV, majd a
  rejtjelezett (XOR-stream) tartalom, a végén 16 bájt pecsét (HMAC-szerű
  SHA-256). A kulcs a programba van beépítve.
* **Ha beleolvasol, értelmezhetetlen karaktereket látsz** – a programon kívül a
  tartalom nem módosítható és nem hamisítható. Nincs benne „név<TAB>összeg”
  sor, amit kézzel át lehetne írni.
* Ha a fájlt mégis átírja valami (hexa-szerkesztő, másik program, sérülés), a
  pecsét nem egyezik, és a program **nem használja fel az adatokat**: a
  névbekérő alján narancssárga figyelmeztetés jelenik meg („A mentésfájlt
  módosították - az adatok nem használhatók.”), a félbeszakított játék pedig
  nem folytatódik. Az egyenlegek nulláról indulnak.
* **Régi, szöveges mentés (a korábbi verziókból):** ha még megvan a régi,
  olvasható `videopoker_scores.txt` / `scores.txt`, azt a program **egyszer**
  átveszi – de csak akkor, ha a fájl tisztán `név<TAB>összeg` sorokból áll, és a
  fájl módosítási ideje **nem későbbi**, mint a program indítása. Az átvétel
  után azonnal titkosított formában íródik vissza.
  Ha a fájlt csak később (a program futása közben vagy utána) hoztad létre, a
  program már hamisításnak tekinti.
* **Mit tegyél, ha figyelmeztetést látsz?** Ha nem te módosítottad a fájlt,
  töröld a mentési mappából a `scores.txt` és `scores.session` fájlt: a játék
  tiszta lappal, de működő mentéssel indul tovább. (A törölt fájlok miatt
  elvesznek a korábbi egyenlegek – ez a védelem ára.)
* A mentésfájl **szándékos szerkesztését ne próbáld**: nem fog sikerülni, és a
  program a korábbi egyenlegeket sem fogja betölteni.

> **Bitdefender / vírusirtó:** a titkosított, pecsételt mentésfájl miatt egyes
> heurisztikus vírusirtók (például a Bitdefender) a *mentésfájlra* vagy a
> programra riaszthatnak, mert a titkosított adat hasonlít a zsarolóvírusok
> viselkedésére. Ez **hamis pozitív**: a program csak a saját mappájában
> (`%APPDATA%\VideoPoker`) ír, hálózatot nem használ. Tedd kivételbe a
> `%APPDATA%\VideoPoker` mappát (és a `bin\` mappát).

## Kifizetési tábla (a tét többszörösei)

| Kombináció | Szorzó |
|---|---|
| Royal Flush | 250× |
| Színsor (Straight Flush) | 50× |
| Póker (négy egyforma) | 25× |
| Full House | 9× |
| Szín (Flush) | 6× |
| Sor (Straight) | 4× |
| Drill (három egyforma) | 3× |
| Két pár | 2× |
| J pár vagy jobb | 1× |

Az **A-2-3-4-5** sor („wheel”) szintén érvényes sornak számít, de nem Royal Flush.

## Irányítás

| Művelet | Gomb |
|---|---|
| Név megadása | beírás + `Enter` |
| Tét módosítása | `–` / `+` / előbeállítások / kattintás az összegre + beírás |
| Osztás / csere | `OSZT` / `CSERE` gomb vagy `Enter` (illetve `D`) |
| Lap tartása | a lapra vagy a „TARTSD” gombra kattintva, `1`–`5`, illetve `Szóköz` |
| Duplázás | `PIROS` / `FEKETE` gomb (sikeres tipp után újra, láncolható) |
| Nyeremény felírása | `FELÍR` gomb |
| Új játékos | `ÚJ JÁTÉKOS` gomb (a jobb oldali sáv alján) |
| Kilépés (a játék mentődik, legközelebb folytatható) | ablak bezárása |

## Képernyőképek

| Tét és osztás | Lapok tartása |
|---|---|
| ![](docs/screenshots/02-tet-es-osztas.jpg) | ![](docs/screenshots/03-lapok-tartasa.jpg) |

| Nyeremény, duplázás elérhető | Sikeres duplázás – Felír |
|---|---|
| ![](docs/screenshots/04-nyeremeny-duplazas.jpg) | ![](docs/screenshots/05-sikeres-duplazas.jpg) |

| Nincs nyerő kéz – KÖVETKEZŐ gomb | Láncolt duplázás (3 sikeres tipp) |
|---|---|
| ![](docs/screenshots/07-kovetkezo-kor.jpg) | ![](docs/screenshots/08-lancolt-duplazas.jpg) |

| Sikertelen duplázás – TOVÁBB |
|---|
| ![](docs/screenshots/05-sikertelen-duplazas.jpg) |

| Vége a játéknak | Módosított mentésfájl – figyelmeztetés |
|---|---|
| ![](docs/screenshots/06-vege-a-jateknak.jpg) | ![](docs/screenshots/09-modositott-mentes.jpg) |

## Felépítés

```
src/game.h, game.cpp      játéklogika: kártya, pakli, kézértékelés, kifizetés,
                          játékos-egyenlegek mentése (platformfüggetlen)
src/image.h, image.cpp    saját PNG-dekóder (inflate implementációval)
src/font.h                beépített bitmap-font (generált, lásd tools/gen_font.py)
src/canvas.h, canvas.cpp  szoftveres rajzoló (formák, átlátszóság, szöveg)
src/ui.h, ui.cpp          a játék állapotgépe, elrendezés és a teljes felület
                          (platformfüggetlen)
src/app_host.h/.cpp       közös gazdagép-réteg: init, frame, billentyű-leképezés
                          – ezt használja a Windows és a Linux változat is
src/platform.h            UTF-8 útvonalak, exe-mappa, mentési hely (Win/Linux)
src/win32_main.cpp        Windows: ablak, eseményhurok, GDI megjelenítés
src/x11.h                 a szükséges Xlib deklarációk (fejléc nélkül)
src/main.cpp              Linux/X11: ablak, eseményhurok, XPutImage
videopoker.cbp            Code::Blocks projekt (Windows, MinGW) - F9-cel fordul
build_win.ps1, .bat       Windows-os fordítás (MinGW-w64), dist\videopoker.exe
build_cards_resource.bat  a kártyaképek beágyazása az exe-be (Code::Blocks post-build)
build_cards_dll.bat       (opcionális) külön kártyaképek DLL építése
src/cards_dll.h/.cpp      (opcionális) külön kártyaképek DLL — alapból nem kell
src/cards_loader.h/.cpp   az exe-be ágyazott képek olvasása (tartalék: DLL, mappa)
tools/pack_cards.py       a PNG-k erőforrás-forrása (.rc + .blob), --check, --info
tools/embed_cards.py      a képek a Linux-os exe-be linkelése (fejlesztői út)
videopoker_cards_dll/cards.rc  generált erőforrás-leírás (RCDATA + VERSIONINFO)
check_dlls.ps1            ellenőrzi az exe DLL-igényét, hiányzókat az exe mellé másol
tests/test_game.cpp       egységek- és folyamattesztek (X nélkül futtathatók)
tools/gen_font.py         a src/font.h újragenerálása (DejaVuSans alapján)
tools/screenshot_main.cpp felület-renderelés PNG-be, X szerver nélkül
tools/win_stub/windows.h  stub a win32_main.cpp szintaxis-ellenőrzéséhez Linuxon
tools/check_cbp.py        a Code::Blocks projekt (statikus linkelés + DLL) ellenőrzése
tools/check_dll_build.py  a DLL buildjének ellenőrzése (dllimport, fájlzár)
```

A logika és a felület teljesen platformfüggetlen; a két platform csak az ablakot
és a kész pixel-puffer megjelenítését adja hozzá (X11 `XPutImage`, illetve GDI
`SetDIBitsToDevice`).

## Fejlesztés

```bash
make test          # tesztek: kézértékelés, mentés, teljes játékmenet
                   # gombkattintásokkal, csőd és névletiltás, PNG-dekódolás,
                   # valamint a közös gazdagép-réteg (billentyűutak)
make screenshots   # a felület PNG-be renderelése (build/shots)
make win-check     # a Windows-os kód szintaxis-ellenőrzése (stub windows.h)
make fonts         # a beépített font újragenerálása
make clean
```

A felület 1280×820-as referenciaméretre készült, de az ablak átméretezhető: a
játéktér arányosan skálázódik, a szövegek pedig a legközelebbi beépített
fontméretre váltanak.
