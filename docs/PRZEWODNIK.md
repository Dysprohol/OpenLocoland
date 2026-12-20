# OpenLocoland - przewodnik gracza

Ten przewodnik jest do v0.2.15-beta.3, wersji testowej. Stabilna v0.2.14 nie ma części oznaczonych
*(wersja testowa)*; jej własny przewodnik: [PRZEWODNIK.md w v0.2.14](https://github.com/Dysprohol/OpenLocoland/blob/v0.2.14/docs/PRZEWODNIK.md).
Gdzie v0.2.14 działa inaczej, tekst to mówi („w v0.2.14: ...”). Edytor map jest wciąż w budowie.
[English version: GUIDE.md](GUIDE.md)

<!-- At the stable v0.2.15 the line above and every "(wersja testowa)" mark and "w v0.2.14" note go. -->


**OpenLocoland** to nieoficjalna, fanowska nowa edycja gry **Locoland** (Gromada / ESDigital Games,
2003). To oryginalna gra z poprawkami dla dzisiejszego Windowsa i kilkoma ulepszeniami. Do tego
dochodzi strona własnych map w menu i **edytor map** wbudowany w grę. Projekt nie jest związany z
właścicielami praw do Locolandu.

Paczka **nie zawiera** gry. Potrzebujesz własnego **Locolanda ze Steama**: instalator bierze z niego
pliki gry i składa OpenLocoland w osobnym folderze. Instalacja ze Steama się nie zmienia: oryginał
dalej uruchomisz ze Steama.

Spis treści:

1. [Instalacja, aktualizacja, odinstalowanie](#1-instalacja-aktualizacja-odinstalowanie)
2. [Pierwsze uruchomienie](#2-pierwsze-uruchomienie)
3. [Co nowego w grze](#3-co-nowego-w-grze)
4. [Własne mapy i POLIGON](#4-własne-mapy-i-poligon)
5. [Edytor map](#5-edytor-map)
6. [Samouczek: twoja pierwsza misja](#6-samouczek-twoja-pierwsza-misja)
7. [Klawisze i narzędzia edytora](#7-klawisze-i-narzędzia-edytora)
8. [Pytania i problemy](#8-pytania-i-problemy)
9. [Gra wieloosobowa (eksperymentalna)](#9-gra-wieloosobowa-eksperymentalna)

## 1. Instalacja, aktualizacja, odinstalowanie

Potrzebujesz Windowsa 10 lub 11 i Locolanda zainstalowanego przez Steam (w dowolnym języku).

**Instalacja.** Uruchom `Setup.exe`. Instalator sam znajdzie twojego Locolanda ze Steama i
zainstaluje OpenLocoland w `C:\Users\<ty>\Games\OpenLocoland`; możesz wybrać inny folder. Na
pulpicie i w menu Start zrobi dwa skróty (każde z tych miejsc ma w oknie instalatora własne pole i
możesz je odznaczyć; aktualizacja pamięta twój wybór i nie przywraca skrótów, które skasowałeś):
- **Locoland** - gra,
- **Locoland - edytor map** - edytor na pustej mapie.

**Język gry.** Lista w instalatorze pokazuje wszystkie języki gry. Wybrać możesz języki swojej kopii
ze Steama i fanowskie tłumaczenia oznaczone **(nieoficjalne)** (czeski), które instalator zbuduje na
dowolnym twoim języku.

Masz czeskie wydanie gry z płyty („Steamland”)? Połóż jego folder `Steamland` obok folderu gry ze
Steama. Jeśli nie masz kopii ze Steama, wskaż go zamiast folderu Steama. Instalator weźmie wtedy do
czeskiego jego własne teksty i czcionki.

Pozostałe języki są wyszarzone. Obok każdego jest polecenie, które pobiera go ze Steama, np.
`download_depot 352130 352132` dla niemieckiego. Wpisz je w konsoli Steama (otworzysz ją, wpisując
`steam://open/console` w pasku adresu przeglądarki albo w oknie Win+R). Poczekaj, aż Steam skończy
pobierać, i uruchom instalator jeszcze raz. Zostawi wybrany język i doda nowy.

Na początku instalator wybiera język Windowsa. Jeśli się nie da - angielski, a jeśli i tego nie ma -
język twojej kopii ze Steama. Zmienisz go na liście.

![Lista języków w instalatorze](img/setup-languages-pl.jpg)

Folder gry jest samodzielny: są w nim twoje mapy, tabele wyników i logi. Profil gracza (imię, wygrane
misje, wyniki, ustawienia dźwięku) jest, jak w oryginale, w rejestrze twojego użytkownika Windows.

**Aktualizacja.** Uruchom nowszy `Setup.exe` i kliknij **Aktualizuj**. Instalator znajdzie
zainstalowaną grę i skopiuje tylko to, co się zmieniło. Twoje mapy (w `maps\` folderu gry), twoje
tekstury (w `mods\textures\`, zob. [własne tekstury](#5-edytor-map)) i twój profil zostają.

Swoją wersję widzisz drobnym drukiem w prawym dolnym rogu menu głównego, w tytule okienka startowego
i okna gry („OpenLocoland v0.2.14”) oraz w osobnym wierszu nad **Sprawdź aktualizacje** w okienku
startowym. **Kopiuj** obok tego wiersza wkłada całą wersję do schowka, gotową do wklejenia w zgłoszeniu
problemu. Numeru samej gry (1.02) nie ma już nigdzie: jest taki sam u wszystkich i nic nie mówi
o twoim OpenLocoland.

Czy jest nowsza wersja, sprawdzisz przyciskiem **Sprawdź aktualizacje** w okienku startowym (zob.
[pierwsze uruchomienie](#2-pierwsze-uruchomienie)). Okienko pyta stronę projektu na GitHubie i zawsze
mówi w małym okienku, co znalazło. Gdy jest nowa wersja, pyta: „Jest nowa wersja v0.2.15 (masz
v0.2.14). Pobrać ją i zainstalować teraz?”
- **Tak** pobiera nowy `Setup.exe` do folderu Pobrane i go uruchamia. Gra się zamyka, żeby instalator
  mógł ją zaktualizować; twoje mapy, wyniki i postępy zostają. Windows może zapytać, czy uruchomić
  pobrany program, tak samo jak po pobraniu czegoś przeglądarką.
- **Później** zostawia to na potem. Linijka pod przyciskiem dalej ma **Pobierz**, a po pobraniu
  **Uruchom Setup**, kiedy tylko zechcesz.
- Link **GitHub** otwiera zamiast tego stronę wydań w przeglądarce. Prawy przycisk myszy kopiuje
  adres.

Bez twojego „Tak” nic się nie instaluje.

Pod przyciskiem są trzy pola. Przytrzymaj nad którymś myszkę, a zobaczysz, co robi.
- **Sprawdzaj aktualizacje przy starcie** (domyślnie zaznaczone): okienko sprawdza samo przy
  otwarciu, najwyżej raz dziennie. Gdy znajdzie nową wersję, zadaje to samo pytanie, raz dla danej
  wersji; potem wspomina o niej już tylko linijka pod przyciskiem. Bez połączenia nie otwiera żadnego
  okna, a linijka spokojnie mówi, że sprawdzenie pominięto.
- **Pobieraj aktualizacje automatycznie** (domyślnie odznaczone): nowa wersja znaleziona przy starcie
  pobiera się w tle, z tymi samymi sprawdzeniami, a potem okienko pyta „Wersja ... jest już pobrana.
  Zainstalować ją teraz?”. Samo dalej nic nie instaluje, a grę możesz uruchomić w trakcie pobierania
  (to je przerywa).
- **Także wersje testowe** (domyślnie odznaczone) dokłada wersje testowe: wydania publikowane przed
  wersją, żeby ją wypróbować, z dopiskiem „(wersja testowa)”. Bez tego pola dostajesz tylko zwykłe
  wydania, a po wersji testowej i tak zostanie ci zaproponowane jej zwykłe wydanie.

Zmiana pola zapisuje się od razu.

Gdy GitHub nie odpowiada (nie ma internetu albo projekt się przeniósł), okienko mówi o tym i podaje
adres projektu z pliku `update.txt` w folderze gry. Ten plik może zmienić późniejszy Setup albo ty.

**Prywatność.** Poza meczem gry wieloosobowej *(wersja testowa)* (zob. [grę wieloosobową](#9-gra-wieloosobowa-eksperymentalna)) -
który w sieci lokalnej łączy się tylko z komputerem drugiego gracza pod wpisanym adresem, a przez
internet z serwerem gry wybranym z listy i przez niego z drugim graczem - sprawdzanie aktualizacji to
jedyna część OpenLocoland, która łączy się z internetem.
Oto dokładnie, co robi:
- Pyta GitHuba (`https://api.github.com/repos/Dysprohol/OpenLocoland/releases/latest`), które wydanie
  jest najnowsze. Robi to, gdy klikniesz **Sprawdź aktualizacje**, a przy zaznaczonym **Sprawdzaj
  aktualizacje przy starcie** także przy otwarciu okienka startowego, najwyżej raz dziennie (bez
  odpowiedzi próbuje znowu przy następnym otwarciu).
- Przy zaznaczonym **Także wersje testowe** pyta zamiast tego o listę wydań (`.../releases?per_page=10`)
  i wysyła to samo.
- Zapytanie niesie tylko nazwę programu i wersję (np. `OpenLocoland/v0.2.14`). Nie ma w nim imienia,
  identyfikatora ani niczego o twoim komputerze czy grach. GitHub widzi twój adres IP, jak każda strona.
- To, co znalazło - datę i najnowszą wersję - zapisuje w rejestrze Windows, razem z wersją, o którą
  ostatnio pytało (to linijka „Masz ... Najnowsza: ...” pod przyciskiem). Nic więcej nie jest
  wysyłane.
- **Tak** albo **Pobierz** ściąga z GitHuba `Setup.exe` tego wydania do folderu Pobrane; przy
  zaznaczonym **Pobieraj aktualizacje automatycznie** robi to też sprawdzenie przy starcie. Sprawdza
  rozmiar pliku, a gdy GitHub go podaje, także SHA-256 z danych wydania. Nic nie jest uruchamiane bez
  twojego „Tak”.

Odznacz **Sprawdzaj aktualizacje przy starcie**, a okienko przestanie sprawdzać samo; przycisk dalej działa. Sam Setup nie
łączy się z internetem: jego link **GitHub** tylko otwiera przeglądarkę, gdy go klikniesz.

**Odinstalowanie.** Uruchom `Setup.exe` i kliknij **Odinstaluj**. Instalator usunie skróty i grę
(OpenLocoland nie figuruje w „Aplikacjach” Windows). Gra ze Steama zostaje bez zmian. Jeśli w folderze
gry są twoje własne pliki - mapy z edytora i dodane, mody, tabele wyników, zrzuty ekranu - instalator
zapyta, czy je zachować: **Tak** zostawia je na miejscu i usuwa całą resztę, więc późniejsza instalacja
w tym folderze znajdzie je z powrotem; **Nie** usuwa folder ze wszystkim, co w nim jest, a zamknięcie
pytania niczego nie usuwa. *(wersja testowa; w v0.2.14 Odinstaluj usuwa cały folder, więc najpierw
skopiuj gdzie indziej swoje mapy i `mods\textures\`.)*

## 2. Pierwsze uruchomienie

Gra zaczyna od okienka startowego z obrazkiem Locolandu. Ustawienia są na prawo od obrazka, w trzech
częściach - obraz, gra, aktualizacje - a przyciski na dole:

![Okienko startowe](img/launcher-update-pl.jpg)

- **Rozdzielczość** - lista na górze po prawej. Poza trybami od 640 x 480 do 1024 x 768 ma tryby
  panoramiczne od 1280 x 720 do rozdzielczości twojego ekranu. Większych nie ma, bo na pełnym ekranie
  część obrazu byłaby poza zasięgiem myszy.
- **Pełny ekran** - pole na lewo od niej. Gdy jest odznaczone, gra działa w **oknie**, a okno pamięta,
  gdzie stało.
- **Grafika** - lista pod rozdzielczością: co rysuje obraz. **LocoFixDraw** (domyślnie) to rysowanie
  samego OpenLocoland, to je sprawdzamy; potrzebuje Direct3D 11, które ma każdy Windows 10 i 11, nawet
  bez porządnej karty graficznej. Pod nim są warstwy rysowania, które sam włożysz do folderu `draw` gry,
  jeśli jakieś są - zobacz [inne warstwy rysowania](#inne-warstwy-rysowania), otwiera je też **?** obok
  listy. Zmiana działa od kliknięcia OK, a aktualizacja jej nie rusza. *(wersja testowa; w v0.2.14
  lista to Automatycznie, DirectX 12 i DirectX 11, a rysuje dgVoodoo2.)*
- **Licznik FPS** i **Limit FPS** - wiersz pod Grafiką: mały licznik klatek u góry ekranu i ile klatek
  na sekundę rysuje gra (domyślnie 60; ∞ to bez limitu). W szybkim teście mapy w edytorze (TEST BEZ
  ZAPISU, `Ctrl+R`) obok licznika widać czas misji.
- **Język** - lista w środkowej części, z językami, które masz (polski, angielski, ...; fanowskie
  tłumaczenie ma dopisek „(nieoficjalne)”). Napisy okienka zmieniają się razem z wyborem. Jeśli
  wybranego języka już nie ma, gra startuje po angielsku, a bez angielskiego - w języku twojej kopii
  ze Steama.
- **Kody twórców** i **Wszystkie misje** - pod językiem, dwa dodatki, domyślnie wyłączone: klawisze
  twórców gry i wszystkie misje otwarte od początku (twoje prawdziwe postępy zostają nietknięte).
- **Mody** - wiersz pod nimi. Mody to foldery, które wkładasz do folderu `mods` gry; dodają do gry nowe
  rzeczy, na przykład osobne działo w edytorze. Pole włącza albo wyłącza je wszystkie (na początku są
  włączone), a obok widać nazwy modów w użyciu. Jeśli któregoś nie dało się wczytać, też to tam widać,
  a `logs\mods.txt` w folderze gry mówi dlaczego. Odznacz pole, a gra będzie taka jak wcześniej.
  *(Wersja testowa: zipy, cała lista i skrypty niżej.)* Mod albo mapę w pliku zip możesz wrzucić do `mods` bez rozpakowywania: gra zrobi to sama przy
  starcie (mapa trafi do twoich map), a zip odłoży do `mods\.zips`. Jeśli folder tego moda już jest,
  nowsza wersja go zastąpi (stary zostaje w `mods\.zips`); inaczej twój folder zostaje, zip czeka, a w
  wierszu widać "pominięte zipy" - `logs\mods.txt` mówi, co zrobić. Przycisk **...** na końcu
  wiersza (albo kliknięcie w wiersz) otwiera całą listę: każdy mod z wersją, autorem i stanem - a przy
  niewczytanym, dlaczego -, twoje własne mapy z modami, których potrzebują (brakujący na czerwono),
  i to, co stało się z zipami; przyciski otwierają folder modów i folder map. Mody mogą zawierać skrypty
  (lista pisze "Zawiera skrypt" przy każdym, który go ma): instaluj tylko mody od osób, którym ufasz.
  Gra blokuje znane sposoby, w jakie skrypt mógłby sięgnąć poza grę, ale to nie piaskownica: zły mod
  nadal może zawiesić grę albo ją wyłączyć.
  Jak zrobić własny mod:
  [Your first mod](modding/MODDING.md) (po angielsku).
- **Sprawdź aktualizacje** - ostatnia część po prawej. Sprawdza, czy jest nowsza wersja OpenLocoland (zob.
  [aktualizacja](#1-instalacja-aktualizacja-odinstalowanie)).
- **Zgłoś problem** i **Folder gry** - na dole po lewej, zob. [pytania i problemy](#8-pytania-i-problemy);
  **OK** uruchamia grę, **Anuluj** zamyka okienko.

Okienko zapamiętuje wybór. Filmy na początku są pomijane i gra otwiera się na ekranie gracza. Utwórz
gracza albo wybierz swojego, a zobaczysz mapę strategiczną z 20 misjami kampanii.

## 3. Co nowego w grze

Misje grają się tak jak zawsze. Oto, co się zmieniło:

- **Okno albo pełny ekran, dowolna rozdzielczość.** W oknie obszar gry ma dokładnie wybraną
  rozdzielczość, a obraz i mysz się zgadzają. Okno startuje na środku ekranu i nie ucieka poza ekran
  po zamknięciu gry zminimalizowanej.
- **Ekrany panoramiczne.** Na dużym ekranie widać więcej mapy, a interfejs trzyma się krawędzi. Misja 1
  (mapa 1024 x 768) i menu są powiększane do wysokości okna. Obiekty i cienie rysują się na całym
  ekranie.

  ![Misja w 1920 x 1080](img/widescreen-mission-pl.jpg)

- **Pasek stanu na całą szerokość.** Na szerokim ekranie dolny pasek biegnie od krawędzi do krawędzi,
  a nie urywa się w połowie.
- **Większy interfejs.** W ustawieniach gry (Ustawienia w menu głównym i w menu pod Esc w misji) jest
  **WIELKOSC INTERFEJSU**. Powiększa dwa albo trzy razy dolny pasek z jego numerami i napisami,
  pieniądze, minimapę, komunikaty, podpowiedzi pod myszą i kursor. Sama mapa zostaje tak samo ostra.
  Póki strona ustawień jest otwarta, na dole ekranu widać pasek i minimapę tak, jak staną w misji.

  Do wyboru są tylko wielkości, na które twój ekran ma miejsce. Dwa razy - na ekranie co najmniej 1328
  pikseli szerokim i 960 wysokim (np. 1920 x 1080), trzy razy - od 1992 x 1440 (np. 2560 x 1440).
  Zmiana działa, gdy wracasz do gry albo zaczynasz misję. Misję 1, małą mapę, gra i tak powiększa na
  cały ekran, więc jej pasek zostaje taki, jaki był.
- **Wielkość minimapy.** Na tej samej stronie jest **WIELKOSC MINIMAPY**: **JAK INTERFEJS** (domyślnie)
  albo normalna, dwa lub trzy razy większa, niezależnie od interfejsu. Póki strona jest otwarta, w
  prawym dolnym rogu ekranu widać ramkę minimapy w tej wielkości. Jeśli ekran jest za wąski na wybraną
  wielkość, minimapa jest tak duża, jak się zmieści, i właśnie taką pokazuje róg.

  Gdy minimapa jest większa niż interfejs, widok da się przesunąć trochę dalej w dół, za krawędź mapy.
  Widać tam wtedy pas, za to minimapa niczego z mapy nie zasłania (przy wielkości samego interfejsu pasa
  nie ma). Kliknięcie w minimapę dalej przenosi tam, gdzie klikniesz. Jasna ramka widoku nie wychodzi
  poza minimapę i nawet na ogromnej mapie łatwo ją znaleźć.
- **Cienie na sobie.** Na tej samej stronie jest **NAKLADANIE CIENI**. W oryginale, gdzie dwa cienie
  na siebie zachodzą, ziemia robi się ciemniejsza niż pod jednym: rząd drzew albo kępa krzaków zostawia
  na ziemi stos ciemnych plam. **JEDEN CIEN** robi z nich jeden równy cień, tak ciemny jak pod jednym
  obiektem. Domyślnie jest **JAK W ORYGINALE**. Zmianę widać od razu, także w menu Esc w misji.
- **Drugi rząd w panelu fabryki.** Fabryka może budować do 14 rodzajów wagonów (klawisze F1 - F12, `[`
  i `]`), ale jej panel pokazywał tylko dziesięć. Jedenasty i kolejne są teraz w drugim rzędzie nad
  pierwszym i można je klikać.
- **Panel fabryki na bieżąco.** Dawniej wagon zostawał szary, choć przy otwartym panelu przybyło
  pieniędzy albo zwolnił się jego limit, i nie dało się go zbudować, dopóki nie wybrałeś fabryki od
  nowa. Teraz rozjaśnia się, gdy tylko można go zbudować, a wagon dodany do listy pojawia się od razu.
- **Lista fabryki w kolorze gracza.** Wagony, które fabryka może zbudować, były czerwonawe obok
  zielonego paska stanu. Teraz są zielone jak pasek (na własnej mapie - w kolorze gracza).
- **Twoje jednostki świecą pod kursorem w kolorze gracza.** Dotąd twoje i neutralne świeciły pod
  myszą tak samo bladożółto. Teraz twoje świecą bladozielono (jaśniej niż zaznaczony pociąg),
  neutralne dalej żółto, a wrogie czerwono.
- **Paski życia i amunicji każdej armii** *(wersja testowa)*. Klawisz **I** albo kursor nad jednostką pokazuje jej paski
  także u wroga, neutralnych i piratów oraz przy działach fortów; numer jednostki i kwadracik
  aktywności tylko u twojej armii. Skrzynki z pieniędzmi i stworzenia nigdy nie mają paska (golem,
  który walczy, ma); roboty, które nie walczą (górnicy, inżynierowie), pokazują swój tylko pod
  kursorem. Forty i kopalnie nie mają w grze życia, więc nie mają paska, jak w oryginale.

  ![Paski nad jednostkami twojej armii, wroga, piratów i neutralnych](img/army-bars-pl.jpg)

- **Dwa forty obok siebie zdobywa się osobno** *(wersja testowa)*. Każde działo należy do swojego fortu (tego, którego
  gniazdo jest najbliżej): zdobycie jednego fortu nie zabiera już połowy sąsiedniego.
- **Minimapa** *(wersja testowa)* pokazuje piratów w ciemnym fiolecie, łatwiejszym do odróżnienia od
  ciemnej zieleni (w v0.2.14: ciemnoszarych), a działa i wieżyczki piratów i neutralnych jako kropki w ich kolorze, tak jak zawsze pokazywała wroga.

  ![Minimapa z piratami w ciemnym fiolecie](img/minimap-pirates-pl.jpg)

- **Środkowy przycisk myszy** przeciąga mapę, także w misjach.
- **Klawisze w pigułce** *(wersja testowa)*. Naciśnij **F1** w misji, a na górze ekranu na 8 sekund pokaże się mała tabelka
  klawiszy: wybieranie, ruch i atak myszą, numery pociągów, punkt naprawczy, fabryka, centrowanie
  widoku. Ponowne **F1** od razu ją chowa. Kiedy wybrana jest fabryka, F1 jak dotąd buduje jej pierwszy
  pojazd i tabelka się nie pokazuje. Rośnie razem z rozmiarem interfejsu, a pełna lista dalej jest na
  stronach Pomocy w menu głównym.
- **Przybliżanie i oddalanie kółkiem myszy.** W misji obróć kółko od siebie, żeby przybliżyć mapę
  (najwyżej trzy razy), a do siebie, żeby zobaczyć jej więcej - aż wypełni ekran. Widok zmienia się
  płynnie, po trochu na ząbek, a przybliżony obraz zostaje ostry. Punkt pod kursorem zostaje na
  miejscu, a pasek, minimapa, komunikaty i kursor nie zmieniają wielkości. Nie działa nad interfejsem
  ani w menu; w edytorze działa nad mapą. Oddalony widok rysuje się dłużej, więc gra działa wtedy
  wolniej, a przybliżony szybciej.
- **Stała liczba klatek** (domyślnie 60), więc gra nie zajmuje już całego rdzenia procesora.
- **Postępy przechodzą z oryginału.** Przy pierwszym uruchomieniu OpenLocoland przejmuje profil z
  oryginału: wygrane misje, wyniki i ustawienia.
- **R prowadzi uszkodzony pociąg do właściwego punktu naprawczego** *(wersja testowa)*. R wysyła zaznaczony pociąg do
  naprawy. Dotąd jechał do punktu naprawczego najbliższego w linii prostej, także neutralnego (który
  twoich wagonów nie naprawia), nawet gdy tory prowadziły do niego naokoło całej mapy. Teraz jedzie do
  twojego punktu naprawczego najbliższego po torach. Do najbliższego neutralnego jedzie dopiero wtedy,
  gdy własnego nie masz (mapa może pozwolić przejąć go po drodze). O tym, czyj jest pociąg, decyduje
  lokomotywa: pociąg, który ciągnie wagony wroga przed swoją lokomotywą, też jedzie do twojego punktu,
  a nie do punktu wroga. Pociągi wroga robią tak samo: każdy
  jedzie do najbliższego po torach punktu naprawczego swojej strony, gdy potrzebuje naprawy, a nie
  wszystkie do jednego. Misje toczą się jak dotąd: w żadnej strona nie ma dwóch punktów naprawczych.
- **Poprawki** części awarii i błędów oryginału, m.in.: awaria, gdy punkt naprawczy przejmował
  wagon wroga, awarie niektórych skryptów misji, rodzaj wagonu, którego fabryka nigdy nie mogła
  zbudować, mysz utykająca na dole ekranu przy drugim monitorze po lewej albo nad głównym, brakujące
  dźwięki i działo fortyfikacji wysuwające się z dołu bez względu na kierunek.
- **Tłumaczenia** (polskie i angielskie) są uzupełnione o brakujące podpowiedzi i nazwy jednostek.
  Mina (ładunek wybuchowy, **Mina**) i kopalnia (budynek, **Kopalnia**) mają wreszcie osobne nazwy.

## 4. Własne mapy i POLIGON

Na lewo od przycisków menu stoi krótka kolumna z czterema kolejnymi, przyciskami OpenLocoland, od góry:

- **OL** otwiera stronę **OPENLOCOLAND**: **WLASNE MAPY** i **WLASNE KAMPANIE**, na kampanie zrobione
  przez graczy (o nich niżej).
- Młotek i klucz (**Edytor map**) uruchamia edytor (zob. [edytor map](#5-edytor-map)).
- Dwie strzałki (**Gra wieloosobowa**) otwierają stronę **GRA WIELOOSOBOWA**: mecz dwóch graczy w jednej
  sieci lokalnej albo przez internet, zob. [grę wieloosobową](#9-gra-wieloosobowa-eksperymentalna).
  *(wersja testowa; w v0.2.14 przycisk jest wyłączony.)*
- Zębatka (**Mody**) otwiera stronę **MODY**: mody, które gra znalazła w swoim folderze `mods` przy
  starcie, zapaloną lampkę przy każdym w użyciu, a przy pozostałych, czy są wyłączone (pole **Mody** w
  okienku startowym), czy nie dało się ich wczytać (`logs\mods.txt` mówi dlaczego).

![Strona własnych map](img/custom-maps-pl.jpg)

Na stronie **WLASNE MAPY**:

- Są tu własne mapy: te dołączone do gry i te, które zrobisz albo dostaniesz od znajomych. Gra
  sama znajduje każdy folder mapy w `maps\` swojego folderu. Skopiowany albo usunięty folder pojawia
  się lub znika nawet przy otwartej stronie. Długą listę przewiniesz strzałkami obok niej, kółkiem
  myszy albo klawiszami w górę i w dół.
- Jeśli mapy nie da się otworzyć (jej folder zniknął, brakuje obrazu terenu albo skryptu), wiersz pod
  listą mówi dlaczego.
- Kliknięcie mapy pokazuje jej odprawę; **URUCHOM GRE** gra ją jak misję kampanii.
- Młotek i klucz na prawo od tytułu mapy (**Edytuj mape**) otwierają ją w edytorze.
- *(wersja testowa)* **IMPORTUJ MAPE** na pasku przycisków bierze `.zip` mapy tak jak IMPORT MAPY w edytorze (zob.
  [zapis, eksport i udostępnianie](#13-zapis-eksport-i-udostępnianie)). Ikona usuwania na lewo od młotka
  i klucza wysyła mapę do Kosza, po dwóch pytaniach; map, które są częścią gry, nie da się usunąć.
- *(wersja testowa)* Mapa, która przynosi mody, zaimportowana w trakcie gry, prosi o uruchomienie gry od nowa: gra
  wczytuje mody tylko przy starcie. Do tego czasu mapa się nie otwiera, ani do gry, ani w edytorze
  (wiersz pod listą mówi dlaczego i znowu proponuje nowy start), a ZAŁÓŻ GRĘ pomija ją na liście map
  meczu.

![POLIGON](img/poligon-pl.jpg)

**POLIGON** to gotowa misja, zrobiona tymi samymi narzędziami, które masz w edytorze. Wróg zbudował na
wschodzie bastion. Bramy pilnują dwa działa fortyfikacji, a za nią stoją jego fabryka i punkt
naprawczy. Z fabryki co jakiś czas wyjeżdżają nowe pociągi. Przebij się i zniszcz je. Pociągi wroga
patrolują jego linie, a pętla toru na wschód od dolnej linii daje miejsce na manewry.

Własna mapa nie jest misją kampanii. Jej wygranie nie odblokowuje misji i nie liczy się do wyniku
kampanii, stopnia ani galerii chwały. Mapa ma własną tabelę wyników. „Ponów misję” w menu pod Esc
zaczyna ją od nowa, a gdy się skończy, menu wraca na stronę własnych map.

**WLASNE KAMPANIE** to serie map zrobionych przez graczy, grane jedna po drugiej jak misje samej gry.
W grze jest jedna: **Alternative Story**. Planowanych jest około dziesięciu misji, a pierwsza jest już
gotowa: **Shen-Ka-Doo** autorstwa owczar, w której prowadzisz szturm na stolicę Shen. Pozostałe
miejsca mówią na razie „JESZCZE NIE ZROBIONA”.

- Kliknij kampanię (albo wybierz ją strzałkami w górę i w dół i naciśnij Enter). Otwiera się jak
  mapa, taka jak mapa strategiczna samej gry: każda misja to punkt na krętej drodze przez mapę. Zielone
  punkty są wygrane, zapalony to misja do zagrania teraz, pozostałe czekają, aż wygrasz poprzednią. Kółko
  to misja jeszcze nie zrobiona. Najedź na misję, żeby zobaczyć jej nazwę; linia pod mapą mówi, kto ją
  zrobił i czy już ją wygrałeś. Kampania z więcej niż dwudziestoma misjami ma kilka stron, przewracanych
  strzałkami na dole albo Page Up / Page Down.
- Kliknij misję, przeczytaj odprawę i naciśnij **URUCHOM GRE**. Po wygranej jej punkt robi się zielony,
  a następny się zapala. Po przegranej albo wyjściu wracasz na mapę kampanii i możesz spróbować jeszcze raz.
- Każdy gracz ma w każdej kampanii własne postępy. Dwudziestu misji gry, ich wyników ani twojego
  stopnia to nie zmienia.
- Młotek i klucz w linii pod mapą otwierają mapę wybranej misji w edytorze. Edytor zapisze ją tylko pod nową nazwą,
  więc kampania zostaje taka, jaka była.
- Kampania to folder w `maps\custom_story\` z plikiem `campaign.ini` i mapami w podfolderach. Żeby
  dodać kampanię, skopiuj tam jej folder. Gdy brakuje którejś mapy, jej misja to mówi, a reszta
  kampanii działa dalej. *(w v0.2.14: folder wprost w `maps\`.)*

## 5. Edytor map

W edytorze autorzy robili swoje mapy, ale gra nigdy go graczom nie udostępniła. Co w nim postawisz,
to gra zagra. Otworzysz w nim każdą mapę: nową, POLIGON albo misję kampanii. Misję kampanii zapisz pod
własną nazwą, zanim zaczniesz ją zmieniać. POLIGON i szablon każda aktualizacja zapisuje od nowa, więc
edytor zawsze zapisuje je pod nową nazwą (proponuje np. `poligon1`).

**Uruchamianie.** Kliknij młotek i klucz w krótkiej kolumnie na lewo od przycisków menu
(**Edytor map**). Gra uruchomi się
od nowa w edytorze,
na nowej pustej mapie: 2048 x 1536, trawa, jeszcze bez nazwy (NOWA MAPA). Skrót **Locoland - edytor
map** na pulpicie od razu otwiera taką mapę.

`Ctrl+S` (albo Menu → **ZAPISZ MAPE**) zapisuje mapę. Za pierwszym razem zapyta o nazwę. Wpisz np.
`most_1`, a mapa trafi do własnego folderu `maps\most_1\most_1.map` i na stronę własnych map. Nowa
mapa, której ani razu nie zapisałeś, znika, gdy ją opuścisz, więc próba edytora nic nie zostawia.

![Edytor](img/editor-factory-pl.jpg)

Co widać:

- **Mapę** taką, jaką ją zrobiono, w bezruchu: nic się nie rusza i żaden skrypt nie działa. Wokół mapy
  jest przyciemniona siatka, a krawędź ma ramkę. Widok przewiniesz 300 px poza krawędź (więcej, gdy
  powiększysz **INTERFEJS EDYTORA**), bo tory mogą biec tam dalej. *(wersja testowa:)* Narzędzia terenu i wody działają tylko
  w ramce. Teren stoi trochę nad nią, więc aż do dolnej linii biegnie pas, w którym ziemia ostatniego rzędu
  gładko schodzi (albo wznosi się) do poziomu krawędzi wokół. Pędzel w tym pasie zmienia ostatni rząd, a
  woda go wypełnia. Regiony oraz bąble i dym wody zostają w ramce.
- **Pasek** na dole, podobny do paska stanu gry. Narzędzia 1 - 0 siedzą w jego gniazdach, a kolejne na
  **listwie** nad nim. Wybrane narzędzie ma ramkę, a nad listwą swój **rząd** ustawień: rodzaj szyny i
  rampę albo podsypkę dla Torów, tekstury dla Malowania terenu, listę wagonów dla Pojazdów, obiekty
  tematu dla Wszystkich obiektów.

  Fabryka, Punkt naprawczy, Fortyfikacja i Kopalnia stawiają armię wybraną w rzędzie armii palety.
  Zmienisz ją klawiszem `K` (w v0.2.14: `A`) albo kliknięciem znacznika z flagą nad gałkami (JAK W MISJACH: każdy
  obiekt swoją). Flaga ma kolor tej armii na tej mapie, a podgląd przy kursorze pokazuje obiekt, jego
  działa i części w jej kolorach. Obok flagi lampka pokazuje stronę gracza (kliknięcie otwiera
  Ustawienia misji). W prawym dolnym rogu jest minimapa; kliknięcie w nią przesuwa tam widok.

  ![Rząd narzędzia Tory nad paskiem](img/track-row-pl.jpg)

- **Wiersz stanu** u góry: narzędzie (albo to, co jest pod myszą), ile kroków można cofnąć i ponowić,
  „nie zapisano” i ostatni komunikat. Gdy czegoś nie da się zrobić, tu przeczytasz dlaczego.
- **Podpowiedzi.** Gdy kursor chwilę postoi, obok pojawiają się klawisze narzędzia, np. dla Torów „klik:
  poczatek / koniec, Ctrl+kolko: rampa, V: rodzaj, srodkowy: usun szyne”. Ruch myszą je chowa. Nad
  przyciskiem albo wierszem (pozycje paska, okrągłe przyciski okien, wiersze okien, lupa palety) tuż
  obok pojawia się to, co on robi; wiersz stanu mówi to samo. **PODPOWIEDZI POD KURSOREM** na górze
  panelu Menu je wyłącza i włącza.
- **Muzyka** w prawym górnym rogu: nazwa pliku, `|<` poprzedni, `>` gra go podczas edycji (`||`
  zatrzymuje), `>|` następny, a pod nimi *(wersja testowa)* `-` ciszej i `+` głośniej, z dziesięcioma kreskami głośności -
  to głośność muzyki samej gry, ta sama co na stronie ustawień. Długą nazwę pliku widać skróconą `..`, a całą
  w podpowiedzi pod kursorem. Tak przesłuchasz muzykę gry przed wyborem
  muzyki mapy w Ustawieniach misji. Na początku wyłączona; edytor pamięta, czy grała i co. **TEST BEZ ZAPISU** i **ZAGRAJ
  ZAPISANA MAPE** grają już muzykę samej mapy.
- **Pora dnia** *(wersja testowa)*, nad muzyką: **DZIEN**, **WIECZOR**, **NOC**, **RANEK**. Mapa jest
  pokazana w świetle tej zapalonej, a to pora dnia, o której zaczyna się misja (zob. „Pora dnia” pod
  panelem obiektu niżej).
- **Przyciski ? i menu** na lewym końcu paska, tam, gdzie gra ma przycisk pauzy.

  **?** (albo `F1`) otwiera pomoc: 45 stron, które mówią w skrócie to, co ten rozdział. Na początku
  jest **spis treści**: po lewej kategorie (PODSTAWY, TORY I POCIAGI, OBIEKTY, MISJA I ZAPIS, TEREN,
  PRZYJAZDY I FABRYKI), po prawej strony tej pod myszą; kliknięcie otwiera stronę. Strona ma za
  tytułem kategorię i numer (5 / 45). Strony zmieniasz strzałkami, `PgUp` / `PgDn` i kółkiem, a do
  spisu wracasz przez **SPIS TRESCI**, `Esc` albo prawy przycisk.

  **Żeby coś znaleźć, po prostu pisz** (albo najpierw kliknij lupę w prawym dolnym rogu okna). Pomoc
  wypisze strony, które mają każde wpisane słowo, w tytule albo w tekście, najlepsze na górze, każdą z
  wierszem, w którym jest słowo. Wielkie litery i polskie znaki nie mają znaczenia, a pisać możesz po
  polsku albo po angielsku. Stronę otworzysz klawiszami w górę i w dół i `Enter` albo kliknięciem;
  znalezione słowa są na niej podświetlone i podkreślone. `Esc` wraca do listy, a na liście czyści
  szukanie.

  ![Spis treści pomocy](img/help-contents-pl.jpg)

  ![Strona pomocy](img/editor-help-pl.jpg)

  **Przycisk menu** otwiera menu edytora ze wszystkimi poleceniami: **NOWA MAPA**, **WCZYTAJ MAPE**,
  **ZAPISZ MAPE**, **EKSPORT MAPY**, **IMPORT MAPY**, **ZMIEN NAZWE / USUN**, **USTAWIENIA MISJI**,
  **ROZMIAR MAPY**, **ZAGRAJ ZAPISANA MAPE**, **COFNIJ**, **PONOW**, **SPRAWDZ TORY**, **ODBIJ
  ZAZNACZONE**, **ZAPISZ OBRAZ MAPY**, **TEST BEZ ZAPISU**, **POWROT DO MENU**, **WYJDZ Z GRY**. Wiersz
  stanu mówi, co robi polecenie pod myszą. Menu otwiera też `Esc`, gdy żaden panel nie jest otwarty i
  nic nie jest w toku.

  **ZAPISZ OBRAZ MAPY** *(wersja testowa, tak jak ODBIJ ZAZNACZONE w tym menu)* zapisuje całą mapę jako jeden obraz PNG, piksel obrazu na piksel mapy: teren,
  wodę, tory i obiekty tak, jak edytor pokazuje je teraz (w jego świetle i porze dnia), bez znaczników
  edytora, zaznaczenia, paska i kursora. To podgląd mapy: `maps\<mapa>\<mapa>.png` w jej własnym
  folderze, zastępowany za każdym razem (mapa jeszcze niezapisana idzie do `Screens` w folderze gry
  jako `<mapa>-<data> <godzina>.png`). Potem okienko mówi, gdzie obraz zapisano i jaki ma rozmiar w
  pikselach, albo dlaczego go nie zapisano; wiersz stanu mówi to samo. Mapa rysuje się przez chwilę
  kawałek po kawałku; nic się na niej nie zmienia i nie jest oznaczona jako zmieniona.

  ![Menu edytora](img/editor-menu-pl.jpg)

  Każde okno edytora (pomoc, menu, Wszystkie obiekty, Pojazdy, Przyjazdy pociągów, panel fabryki) ma
  po lewej te same **siedem okrągłych przycisków**, tam, gdzie menu gry pod Esc ma swoje. Od góry:
  **ustawienia misji**, **cofnij**, opcje (zawsze ciemny: ustawienia gry są w menu głównym, a w **TEST
  BEZ ZAPISU** pod `Esc`), **pomoc** do tego okna, **armia**, **powrót do menu** (najpierw pyta, czy
  zapisać zmiany, a gdy nie ma czego - czy na pewno wrócić) i **powrót do mapy**. Przycisk armii to
  flaga w kolorze tej armii na tej mapie. Kliknięcie przełącza JAK W MISJACH, NASI, WROG, NEUTRALNI,
  PIRACI - tak samo jak wiersz **ARMIA** okna (w Przyjazdach pociągów **KTO** przyjazdu).

  Ciemny przycisk nic w danym oknie nie robi, a to, co robi przycisk pod myszą, pojawia się obok niego.
  W prawym dolnym rogu okna jest okrągłe gniazdo z **lupą** szukania - we Wszystkich obiektach,
  Pojazdach i pomocy. W Przyjazdach pociągów, panelu fabryki i menu nic się nie szuka, więc lupa jest
  tam szara i przygaszona, a pod oknem nie ma pola.

**Większy edytor.** **INTERFEJS EDYTORA** w ustawieniach gry (pod **WIELKOSC INTERFEJSU**) powiększa
dwa albo trzy razy pasek edytora z jego wierszami, wiersz stanu, podpowiedzi, przyciski ? i menu oraz
każdy panel, niezależnie od interfejsu gry; mapa zostaje tak samo ostra. Wielkości są te same co w
grze (dwa razy od 1920 x 1080, trzy razy od 2560 x 1440), a zmianę widać od razu. **TEST BEZ ZAPISU**
pokazuje pasek gry w wielkości ustawionej dla gry.

**Poruszanie się.** Przewijasz mapę, podjeżdżając myszą do krawędzi ekranu, klawiszami strzałek albo
przeciągając ją środkowym przyciskiem myszy.

**Powiększenie.** Kółko myszy nad mapą oddala widok (aż do całej mapy, jeśli się mieści) albo go
przybliża (najwyżej trzy razy). Punkt pod kursorem zostaje na miejscu, jak w misji. `Ctrl+0` wraca do
100 %, a wiersz stanu podaje powiększenie. Pasek, panele i wiersz stanu nie zmieniają wielkości, a
narzędzia działają na mapie tak samo. Oddalony widok edytor rysuje dłużej, więc działa wtedy wolniej.
Test mapy zaczyna się w powiększeniu gry, a po powrocie wraca twoje.

Obrót, rozmiar pędzla, rampa Torów i promień rozrzucania są pod Ctrl+kółkiem; klawisze działają jak
zawsze, a Shift+kółko to wysokość (niżej). Nad paskiem i jego wierszami kółko nic nie robi, a w otwartym panelu (pomoc,
paleta) przewraca strony.

*(wersja testowa)* Jeśli wolisz obracać i zmieniać pędzel samym kółkiem, otwórz okno Menu i kliknij **KOLKO: POWIEKSZENIE**
w linii jego tytułu. Zmieni się na **KOLKO: NARZEDZIE**: teraz kółko obraca, zmienia pędzel i ustawia
rampę, a Ctrl+kółko powiększa. Drugie kliknięcie przywraca to, co było. Edytor pamięta twój wybór, a wiersz
stanu, podpowiedzi i strony pomocy podają wtedy właściwy ruch. Sama gra (misja, szybki test mapy) i tak
powiększa samym kółkiem.

**Jedna zasada wysokości** *(wersja testowa; w v0.2.14 Shift+kółko przesuwa tylko zaznaczony obiekt)*.
Shift+kółko i `PgUp` / `PgDn` zmieniają wysokość tego, na czym działa narzędzie, cokolwiek mówi KOLKO:
POWIEKSZENIE / NARZEDZIE, a `Home` ją przywraca: zaznaczony obiekt (region: jego poziom); przy stawianiu -
WYSOKOSC obiektu do postawienia i kalkomanii, które kładzie pędzel Kalkomanie; wysokość mostów narzędzia
Mosty ponad wybraną; rampa narzędzia Tory (następne szyny wznoszą się albo opadają); poziom zaznaczonej
wody; POZIOM nowej wody z PROSTOKATA narzędzia Woda i lawa, tak jak POZIOM `-` `+`. Ząbek kółka albo klawisz przesuwa obiekt o 4
(`Shift+PgUp` o 16), a taflę o 1 (`Shift+PgUp` o 4). Tabliczka obok pokazuje wysokość, gdy się zmienia.
Jezioro narzędzia Woda i lawa bierze poziom z wody, która tam jest, albo z terenu, więc tam klawisze tylko
to mówią (a w pociągnięciu Shift to gumka: nic się nie zmienia). Malowanie, podsypka i Wysokosc terenu nie
mają własnej wysokości: Shift+kółko zmienia ich pędzel, jak dotąd. Ctrl+kółko zostaje przy swoim (rozmiar
pędzla, obrót, rampa).

**Własne tekstury** (pierwszy krok w stronę modów). Włóż obrazki do folderu `mods\textures\` w
folderze gry (Setup zakłada go razem z notką). **Malowanie terenu** pokaże je za teksturami gry, po
napisie **WLASNE:**, w kolejności nazw plików; nazwę pliku widać pod myszą i w wierszu stanu. Zasady:
- PNG, BMP albo JPEG, od 8 x 8 do 1024 x 1024 pikseli,
- najwyżej 32 obrazki i razem 4 miliony pikseli (np. szesnaście po 512 x 512),
- mały obrazek powtarza się częściej; 128 x 128 do 256 x 256 to mniej więcej skala gry.

Obrazek kładzie się obok siebie, taki, jaki jest, każda kopia prosto. Żeby teren nie miał szwów, użyj
obrazka zrobionego do kafelkowania. W rzędzie **OBROT** (0, 90, 180, 270; także `R` i `E`) i
**UKLADANIE** (**OBOK SIEBIE** albo **LUSTRZANIE**) ustawiają, jak kładzie się wybrana tekstura, także
tekstura gry (te zaczynają, jak zawsze, od lustrzanego). Przezroczystość PNG jest zachowana:
przezroczyste miejsca zostawiają teren bez zmian, a półprzezroczyste mieszają się z nim.

Wszystko to mówi też plik `_README.txt` w tym folderze, w języku twojej gry (Setup zapisuje go od nowa
przy każdej aktualizacji). Edytor czyta folder wtedy, gdy pierwszy raz potrzebuje tekstur, więc po
dodaniu obrazków uruchom grę ponownie. Obrazek, którego nie może wziąć (uszkodzony, za mały, za duży, o
jeden za dużo), pomija. Rząd pokazuje wtedy **POMINIETE:** i ile ich jest (wiersz stanu też), a plik
`logs\LocoFix.log` mówi, które i dlaczego.

Tekstury może też przynieść mod, we własnym folderze `textures` (`mods\<mod>\textures\`). Pojawiają się
za twoimi, nazwane nazwą moda i pliku (`grass-pack:grass.png`), a podpowiedź przy kursorze mówi, z którego
są moda. Przy wyłączonym w launcherze polu **Mods** ich nie ma ([modding/MODDING.md](modding/MODDING.md)).

To, co namalujesz, trafia do obrazu terenu samej mapy. Zapisana albo wyeksportowana mapa wygląda więc
tak samo na każdym komputerze, także bez twoich obrazków. Aktualizacje przez Setup nie ruszają twoich
obrazków w tym folderze. Używaj tylko obrazków, do których masz prawo: własnych albo takich, których
licencja pozwala umieścić je w mapie, którą udostępniasz.

**Podstawy edycji** (narzędzie Zaznacz, klawisz 1):

| Czynność | Jak |
|---|---|
| zaznaczenie | kliknij obiekt; zaznaczony ma wokół kółko. Gdy pod kursorem jest kilka rzeczy, najpierw liczą się wagony i jednostki, potem inne obiekty, na końcu szyny, a spośród nich najmniejsza. Wiersz stanu podaje jego położenie x, y i wysokość z |
| przesunięcie | przeciągnij obiekt. Shift+strzałki przesuwają go o piksel, Ctrl+Shift+strzałki o 8 - gdy siatka nie pasuje. Przytrzymany klawisz to jeden krok cofania. Wagonu, szyny, miny, fabryki, punktu naprawczego i semafora tak nie przesuniesz: trzymają się toru, przeciągnij je |
| obrót | R / E albo Ctrl+kółko |
| wyżej / niżej | PgUp / PgDn o 4 (z Shiftem o 16) albo Shift+kółko, od 512 pod ziemią do 400 nad nią. Home stawia obiekt z powrotem na ziemi. Wysokość nad ziemią widać w wierszu stanu |
| zmiana armii | K (w v0.2.14: A): nasi, wróg, neutralni, piraci; flagi zmieniają kolor. Przy stawianiu K wybiera armię następnego obiektu; przy kilku zaznaczonych rzeczach K zmienia wszystkie |
| przełączenie aktywności *(wersja testowa)* | A na wagonie: aktywność tego wagonu, Ctrl+A: całego składu, jak w grze (niżej: "Aktywność, życie i amunicja pociągu") |
| usunięcie | Del (Shift+Del: cały pociąg). Narzędzie Usun: kliknij obiekt albo przeciągnij z wciśniętym przyciskiem, a zniknie wszystko, nad czym przejdzie kursor (jeden krok cofania). Shift+klik: cały odcinek toru. Rząd nad paskiem to filtr: **BIERZE** wszystko albo tylko szyny, rośliny i ozdoby, budynki, jednostki i pociągi, efekty, albo **TEN RODZAJ** (Alt+klik na obiekcie go wybiera); **ARMIA** zawęża to do jednostek i budynków jednej strony. Reszta pod kursorem zostaje |
| cofnij / ponów | Ctrl+Z / Ctrl+Y - każdą zmianę, do 500 ostatnich kroków |
| kopiuj / wstaw / obok | Ctrl+C / Ctrl+V / Ctrl+D. Ctrl+V wstawia kopię pod kursorem. Skopiowane rzeczy trafiają też do schowka Windows, więc wstawisz je w drugim edytorze, uruchomionym obok, na innej mapie: fortyfikację z działami, zamrożony młyn, cokolwiek skopiowałeś |
| panel obiektu | prawy przycisk myszy na obiekcie |

**Stawianie.** Obiekt staje tam, gdzie go postawisz, także na innych obiektach. Fabryka, punkt
naprawczy, fortyfikacja, kopalnia, semafor, skrzynka z pieniędzmi, wrak i pirackie urządzenia toru
postawione blisko szyny przyciągają się do toru tak, jak stoją w misjach; podgląd pokazuje gdzie, a
wiersz stanu mówi „na tor”. Z **Shiftem** albo z dala od toru obiekt zostaje pod kursorem, obrócony
tak, jak wybrałeś (fabryka, punkt naprawczy ani semafor nie dostają wtedy linii).

- **Mina** staje tylko na punkcie toru.
- We **wrotach fabryki** (w jej środku) nic nie stanie: fabryka usuwa to, co tam stoi, gdy buduje
  wagon.
- **Flaga** powiewa na własnym maszcie, z wiatrem, jak flagi w misjach. Z Shiftem postawiona nad masztem
  albo dworcem trafia na niego, w miejsce jego flagi. `R` / `E` obracają flagę masztu, a `Shift+R` /
  `Shift+E` flagę dworca.

**Panel obiektu** (prawy przycisk) ma armię, obrót, wysokość (niżej, wyżej, na ziemi) i usuwanie.
Coś, co się rusza - wiatrak, pompa wiatrowa, pompa naftowa, fontanna, flaga - ma jeszcze **ZAMROZONY**:
ustaw go na **TAK**, a stanie w miejscu, a **KLATKA** `-` / `+` wybiera, który obrazek ruchu zostanie
na ekranie. Tak samo stoi potem w grze, jak zepsuta pompa albo młyn bez wiatru, i dalej można go
zniszczyć.
Semafor ma tu też kolor i linię, a fortyfikacja, kopalnia i cytadela - działo w każdym gnieździe
(puste, działo albo rakiety). Gdy panel jest otwarty, gniazda są ponumerowane na murze, a kliknięcie
działa otwiera panel jego budowli. Prawy przycisk gdzie indziej albo `Esc` zamyka panel.

**KOLOR RODZAJU** *(wersja testowa)* w panelu daje każdemu obiektowi tego rodzaju, każdej armii, kolor na tej mapie:
budynki zostają tymi samymi budynkami, tylko w innym kolorze. **CIEMNY KAMIEN**, **POPIOL**, **PIASEK**,
**RDZA** i **MECH** są liczone z własnych kolorów tego rodzaju, więc każdy dobrze na nim wygląda;
**WLASNY...** otwiera **CZERWONY**, **ZIELONY** i **NIEBIESKI** z `-` / `+` oraz **WSZYSTKO**: **CIEMNIEJ** /
**JASNIEJ**. **Z GRY** przywraca kolor gry. Kolor widać od razu, cofa go Ctrl+Z i zapisuje się w skrypcie
mapy, więc jest też w Run the level i w grze. Wieczorem i nocą kolor ciemnieje tak, jak kolory samej
gry. Jednostka albo flaga nosi kolor swojej armii, więc jej panel o tym mówi zamiast tego; mapa z
własnym skryptem (bez bloku edytora) pokazuje wiersz, ale go nie zmienia. Narzędzie Tory ma ten sam
wybór dla szyn, które kładzie: **KOLOR** w swoim rzędzie (zob. narzędzie Tory).

**Pora dnia** *(wersja testowa)*. Nad odtwarzaczem muzyki w prawym górnym rogu są cztery przyciski:
**DZIEN**, **WIECZOR**, **NOC** i **RANEK**. Mapa jest zawsze pokazana w świetle tego zapalonego, a to
to samo ustawienie co Ustawienia misji > **SWIAT** > **PORA DNIA**, czyli pora, o której zaczyna się
misja: zmień je w jednym miejscu, a pokażą je oba; cofa je Ctrl+Z i zapisuje się z mapą. Światło to
tylko wygląd mapy: jej obraz, kolory i wypalone cienie zapisują się tak samo, w jakiej porze byś nie
pracował. Na misji kampanii albo mapie z własnym skryptem autora przyciski tylko pokazują to światło -
mapa zostaje przy swojej porze, a podpowiedź to mówi.

Jak przemalować budynek na ciemny kamień: kliknij go prawym przyciskiem, w **KOLOR RODZAJU** kliknij
**CIEMNY KAMIEN**, potem **NOC** w prawym górnym rogu, żeby zobaczyć go nocą, i zapisz mapę.

W każdym panelu (obiektu, przyjazdów, fabryki) wiersz stanu u góry mówi, co robi wiersz panelu pod
myszą. To, co można kliknąć, jest w nawiasach, np. [TAK]. Pozostałe napisy mówią, czym jest wiersz
albo co jest ustawione.

![Panel fortyfikacji](img/editor-fort-panel-pl.jpg)

## 6. Samouczek: twoja pierwsza misja

Zrobimy małą misję. Pociąg gracza przyjeżdża zza zachodniej krawędzi mapy, a gracz ma fabrykę i punkt
naprawczy. Wróg ma na linii fortyfikację z dwoma działami i pociąg na patrolu. Misja jest wygrana, gdy
wrogowi nie zostanie żadna jednostka.

### 1. Nowa mapa

Edytor startuje na pustej mapie 2048 x 1536 z trawą. Możesz zrobić misję od razu na niej i zapisać ją
pod własną nazwą (`Ctrl+S` za pierwszym razem o nią zapyta, np. `most_1`). Jeśli chcesz inny teren
albo rozmiar, kliknij przycisk menu → **NOWA MAPA**:

![Okno Nowa mapa](img/new-map-pl.jpg)

- **Nazwa** - nazwa mapy, a zarazem jej folderu w `maps\` (dla `most_1` mapa to
  `maps\most_1\most_1.map`). Do 64 znaków: litery angielskie, cyfry, spacje i znaki dozwolone w
  nazwach plików Windows.
- **Teren** - *pusta mapa* z jednej tekstury (trawa, piasek, śnieg, skała ...; płaska i goła, do
  malowania), *łąka* albo teren jednej z map kampanii.
- **Rozmiar** - dla pustej mapy albo łąki od 512 do 4096 px w każdą stronę, co 256 (`-` i `+`), ale
  powierzchnia najwyżej taka jak 4096 x 3072: szersza mapa musi być niższa. Możesz też wziąć gotowy
  rozmiar: 1024 x 768 (mała, jak misja 1), 2048 x 1536 (jak większość misji) albo 3072 x 2304 (duża).
  Linijka pod gotowymi rozmiarami ostrzega, gdy mapa jest duża (większa niż 3072 x 2304 - malując ją,
  zapisuj często) albo za duża. Na początek weź 2048 x 1536.
- **Wysokość terenu** - dla pustej mapy albo łąki: na jakiej wysokości zaczyna cały teren, od 0 do 200
  (`-` i `+` co 10). 70 mają równiny w misjach i tyle dostaniesz, jeśli nic nie zmienisz. Zacznij
  wyżej, gdy chcesz kopać doliny, rzeki i głębokie jeziora, niżej, gdy mapa będzie głównie z gór,
  które usypiesz. O mniej więcej tyle samo chowa się w grze górny skraj mapy, więc nie idź wyżej, niż
  trzeba.

Kliknij OK, a edytor otworzy nową mapę. Ma już skrypt misji i teksty zrobione z szablonu; uzupełnisz
je w kroku 10. Rozmiar zmienisz później przez **ROZMIAR MAPY** w menu. Mniejsza mapa traci teren i
obiekty za nową krawędzią; tor może biec jeszcze 300 px dalej, poza zasięgiem wzroku.

### 2. Pomaluj teren

Wybierz **Malowanie terenu** z listwy. Jego rząd nad paskiem ma:
- tekstury wzięte z map kampanii: trawa, jasna trawa, runo leśne, piasek, pustynia, śnieg, lód, skała,
  ciemna skała, lawa, bagno, dno jeziora, trawnik, bujna trawa, wysoka trawa, sucha trawa, jesienna
  trawa, suche zarośla, torfowisko, kamienne płyty, sucha glina, rumowisko, zaspa. Gdy najedziesz na
  którąś myszą, nad nią pojawia się jej nazwa,
- **łąkę** - teren nowej mapy *łąka*, który nigdy się nie powtarza i styka się z takim samym terenem
  bez szwu (nie ma dla niej OBROTU ani UKLADANIA),
- twoje własne tekstury, jeśli jakieś dodałeś (zob. [własne tekstury](#5-edytor-map)).

Tekstury wybierają też `[` i `]`. Dalej w rzędzie są **ROZMIAR** (8 - 200 px; także Ctrl+kółko),
**SILA** (ile pokrywa jedno pociągnięcie; słabszym zmieszasz tekstury) i **KRAWEDZ** miękka albo twarda.
Maluj, przeciągając z lewym przyciskiem. Prawy przycisk (albo Shift+przeciąganie) przywraca oryginalny
obraz, cały za jednym przejazdem: KRAWEDZ i SILA są tylko do malowania. Alt+klik pobiera teksturę
spod kursora, także z obrazu pomalowanego i zapisanego wcześniej.
Pociągnięcie zaczęte na mapie trwa też nad paskiem, dopóki nie puścisz przycisku. Namaluj piaszczystą
drogę tam, gdzie pobiegną tory, i kilka plam innych tekstur. Pomalowany obraz zapisuje się razem z mapą.

### 3. Woda, bagno, lawa

*(wersja testowa: cały ten krok - KSZTALT, DNO, GUMKA, wody jako rzeczy mapy. W v0.2.14 narzędzie ma
tylko RODZAJ i ROZMIAR, jego gumka zostawia suchy teren, tafle wody kładzie wiersz TWORZY narzędzia
Region i Region jasnej wody we Wszystkich obiektach, a jezioro podnosi się, przesuwając jego region.)*

Wybierz **Woda i lawa** z listwy. W jej rzędzie są **RODZAJ** (jasna woda, ciemna woda, bagno, bagno 2,
lawa; `W` je przełącza), **KSZTALT** (PEDZEL albo PROSTOKAT, przełącza `S`), a dla pędzla **ROZMIAR** i
**DNO** (WL maluje pod pędzlem dno danego rodzaju - piasek pod jasną i ciemną wodą, muł bagna, ściółkę lasu pod
bagnem 2, pomarańcz lawy pod lawą - nigdy poniżej dolnej linii mapy; WYL, domyślnie, zostawia pod wodą
własne kolory terenu). Pędzlem przeciągaj, żeby położyć wodę: narzędzie obniża teren w nieckę z brzegiem,
kładzie powierzchnię wody i dodaje jej efekty (kręgi na wodzie, bąble, wybuchy lawy) oraz region, w
którym wybuchy rozpryskują wodę.

Gra rysuje wodę w kwadratach 128 px, po jednym rodzaju na kwadrat. Inna woda w kwadracie zmienia się na
nowy rodzaj dopiero wtedy, gdy zamalujesz ją tam, jednym pociągnięciem albo kilkoma, tak że widać jej
mniej niż ok. 32 x 32 px. Do tego czasu zostaje, jaka była, a wiersz stanu to mówi: w tym kwadracie nic
się nie zmienia - teren nie jest kopany, a twoja woda kończy się na prostej krawędzi kwadratu - dopóki
nie zamalujesz tam dość innej wody. Kwadraty, które się zmienią, są najpierw obrysowane. Gdzie dwie
wody leżą nad jednym miejscem, widać tę wyżej.

Prawy przycisk albo Shift+przeciąganie zabiera każdą wodę. Co jeszcze robi, mówi wiersz pędzla **GUMKA**:
- **TYLKO WODA** (domyślnie) zabiera samą wodę, a teren zostawia, jaki jest teraz - nieckę, jej dno i to, co
  tam potem ukształtowałeś. Gra rysuje wodę całymi kwadratami 128 px, więc woda kwadratu znika, gdy pędzel
  przejdzie prawie po całej (poza pędzlem zostaje mniej niż ok. 32 x 32 px); kwadrat przejechany tylko w
  części zostaje z wodą. Żeby zmniejszyć jezioro wzdłuż krzywej, podnieś jego brzeg narzędziem Wysokosc terenu.
- **TEREN TEŻ WRACA** oddaje teren sprzed jeziora, z wysokością i teksturami (dno też znika), z krawędzią tak
  miękką jak pędzel, także po zapisaniu i ponownym wczytaniu mapy: edytor trzyma go w małym pliku obok mapy
  (`<nazwa>.lakes`), który jedzie z mapą przy eksporcie, zmianie nazwy i w zipie. Na mapie zapisanej
  starszą wersją i na jeziorach samych misji zostaje suchy ląd, tak wysoki jak teren wokół, w kolorach
  pobliskiego gruntu.

W obu trybach efekty kwadratu (kręgi, bąble, wybuchy) znikają z jego wodą, a region rozprysku wody i jej
mgła kurczą się do tego, co z niej zostało (i znikają z ostatnim kawałkiem). Woda położona PROSTOKATEM
leży na terenie, więc tam znikają tylko jej kwadraty, a teren zostaje, jaki był.

Pędzel kładzie dany rodzaj wody na całej mapie na jednym poziomie, tak jak w misjach - ale pociągnięcie
zaczęte na wodzie, którą zmieniłeś (przesuniętej, podniesionej, wklejonej, podzielonej albo położonej
PROSTOKATEM), maluje w tę wodę, na jej własnym poziomie, i zostawia ją osobną wodą. Gumka zabiera taką
wodę kwadrat po kwadracie jak każdą inną. Robot piechoty, który wejdzie w lawę (tam, gdzie lawa
przykrywa teren), ginie. Woda nikomu nie szkodzi, chyba że tak postanowi skrypt mapy (misje 11, 16 i 17).

**Woda jako jedna rzecz** (strona pomocy 55). Narzędziem **Zaznacz** kliknij jezioro, jamę z lawą albo
taflę tam, gdzie nie stoi żaden obiekt: zaznacza się cała woda - powierzchnia, efekty i region rozprysku -
z narysowanym obrysem. Drugie kliknięcie w to samo miejsce bierze wodę pod nią. Jeziora jednego rodzaju,
których kwadraty 128 px się stykają, choćby rogiem, to jedna woda: zaznaczają się, przesuwają i usuwają
razem. Gdy widoczna woda się nie łączy, jej panel ma **CZESCI** z **PODZIEL**: każda część staje się
osobną wodą (nic się nie przesuwa; jeden krok cofania).
- Przeciągnij zaznaczoną wodę, żeby przesunąć ją na jej poziomie (także za krawędź mapy); przeciąganie
  zaczęte na niezaznaczonej wodzie rysuje ramkę, jak dotąd. Shift+strzałki przesuwają ją o piksel
  (Ctrl+Shift: o 8).
- `PgUp` / `PgDn` albo Shift+kółko zmieniają jej poziom o 1 (Shift+PgUp: o 4); `Home` kładzie ją tuż nad
  terenem pod jej środkiem. Wodę widać tylko tam, gdzie teren jest niżej niż jej poziom: jezioro
  wykopane w płaskim terenie i przesunięte gdzie indziej leży tam pod ziemią (dół zostaje, gdzie go
  wykopano). Jej obrys robi się wtedy czerwony, a wiersz stanu to mówi - `Home` ją podnosi.
- `Del` albo kliknięcie narzędziem Usun usuwa ją; dół w terenie zostaje. Przeciąganie narzędziem Usun
  zaczęte na wodzie zabiera każdą wodę, nad którą przejdzie; zaczęte gdzie indziej - zostawia je.
- Ctrl+C / Ctrl+V / Ctrl+D kopiują ją, w tym edytorze.
- Prawy przycisk otwiera jej panel: **POZIOM**, **RODZAJ** (ta sama woda z innego rodzaju, z jej efektami i
  rozpryskami), **MGLA** (BRAK, POD WODA - mgiełka misji 5 pod powierzchnią -, MGIELKA, PYL, OPAR, LUNA,
  wokół jej poziomu; **WYGLAD MGLY** rozjaśnia albo przyciemnia), **ROZPRYSK** (jej region rozprysku; taki,
  który stoi z dala od niej, da się przywrócić), kopiowanie i **USUN**.

  ![Zaznaczone jezioro i jego panel](img/water-panel-pl.jpg)

Każda zmiana to jeden krok cofania. Rząd narzędzia Woda i lawa wymienia **WODY** mapy: kliknij jedną, żeby
ją zaznaczyć i obejrzeć. Woda, którą zmieniłeś, zachowuje swój poziom i zostaje osobno od jeziora tego
samego rodzaju obok; tafla wzbierającej wody jej nie rusza. Mapa, której wód nie ruszasz, zapisuje się
dokładnie jak dotąd. Gdy w regionie rozprysku wody stoją ludzie albo stworzenia, ten region zostaje na
miejscu jako ich teren chodzenia, a woda dostaje nowy region - wiersz stanu to mówi. Gdzie dwie wody na
siebie zachodzą, obie widać tam, gdzie teren jest niżej od obu; wyższa nie zakrywa jeszcze niższej.

Drugi sposób jest taki, jak robiły to misje (strona pomocy 32): **KSZTALT: PROSTOKAT** kładzie dany rodzaj
jako płaską taflę na kwadratach 128 px prostokąta, z prostymi brzegami, bez brzegu terenu i bez efektów -
na sadzawkę, zalaną łąkę albo lawę w jamie.
- Przeciągnięcie zaczęte na wodzie tego rodzaju powiększa tę wodę, na jej poziomie; zaczęte gdzie indziej
  tworzy nową wodę tuż nad terenem pod nim albo na poziomie z wiersza **POZIOM** `-` `+` (`PgUp` / `PgDn`,
  Shift+kółko; `Home` albo NOWA: znowu tuż nad terenem). Kwadraty, które położy, widać w trakcie przeciągania.
- Shift+przeciągnięcie albo prawy przycisk zabiera kwadraty tego rodzaju z prostokąta.
- **CALA MAPA** kładzie go wszędzie, gdzie jeszcze nie ma wody, pod terenem (albo na POZIOMIE).

Do 17.12.2026 takie tafle kładł wiersz TWORZY narzędzia **Region**, a Wszystkie obiekty miały **Region
jasnej wody**; obu już nie ma - narzędzie Region robi tylko regiony. Region jasnej wody, który już jest na
mapie, jest wodą: zaznaczasz go jak każdą inną.

Taflę widać tylko tam, gdzie teren jest niżej niż jej poziom. Żeby zrobić jezioro albo jamę z lawą,
obniż pod nią teren narzędziem Wysokosc terenu. Tam, gdzie ma jej nie być widać, trzymaj ją co
najmniej 5 poziomów pod terenem. Możesz też podnieść taflę i zalać teren. Skrypt mapy może ją podnosić
i obniżać w czasie gry, jak powódź w misji 15; **Przypływ wody** w Ustawieniach misji dopisze to sam
(krok 10).

Narzędzie **Wysokosc terenu** kształtuje teren. W jego rzędzie nad paskiem wybierasz tryb:
- **PODNIES/OBNIZ** - lewy przycisk podnosi, prawy obniża,
- **WYROWNAJ**,
- **WYGLADZ**,
- **RAMPA** - przeciągnij z jednego punktu do drugiego, a dostaniesz równy spadek między ich
  poziomami, np. podjazd na płaskowyż,
- **NIEROWNOSCI** - lekkie, losowe nierówności,
- przycisk **NAPRAW MAPE** (niżej).

**NAPRAW MAPE** *(wersja testowa)* nie zmienia ani wysokości, ani kolorów, ani obiektów. Obraz terenu wie,
jak wysoko leży każdy jego punkt, i dzięki temu wodę i obiekty widać przed nim albo za nim. Starsze
edytory mogły zostawić płaty obrazu obok terenu: wodę na suchym lądzie, obwódkę dziwnych pikseli po
zabranym jeziorze albo ląd, który na zawsze zakrywa jezioro. Jedno kliknięcie poprawia każdy taki piksel
całej mapy, a wiersz stanu mówi ile; jedno cofnięcie to przywraca. Zostawia dno i brzeg jeziora oraz
wzgórza narysowane w obrazie własnego terenu misji, jeśli na takim zaczęto mapę (porównuje mapę z obrazem
tej misji); czego nie umie rozróżnić, zostawia i to mówi.

Są tam też **ROZMIAR** (także Ctrl+kółko), **SILA** (jak szybko pędzel działa) i **KRAWEDZ** miękka
albo twarda (twarda robi urwiska i płaskowyże). `M` przełącza tryby, a Shift wyrównuje i Ctrl wygładza
na jeden ruch. Pędzel trzymany w miejscu działa dalej. Poziom pod kursorem widać w wierszu stanu.

Obraz terenu idzie za wysokościami. Wzgórze wygląda jak wzgórze, z cieniem, i zasłania to, co stoi za
nim, w edytorze i w grze. Obraz zapisuje się z mapą; na terenie misji kampanii staje się własnym
obrazem mapy. Gdy narzędzie jest wybrane, poziomice co 4 poziomy pokazują wysokości. `H` pokazuje je
przy każdym narzędziu.

**Wyrównywanie** bierze poziom miejsca, w którym zaczynasz ruch, albo poziom pobrany przez Alt+klik.
Zacznij na torze, a zrobisz płaskowyż na wysokości toru. Obiekty zostają na ziemi. Torów i terenu tuż
przy nich narzędzie nie rusza (w jego rzędzie **TORY: NIE ZASLANIANE**), więc szyny zostają widoczne w
wykopie. Przy **ZASLANIANE** pędzel zmienia i ten teren, a wtedy teren może przykryć szyny.

Sam obiekt podniesiesz albo zagłębisz klawiszami `PgUp` / `PgDn` (albo Shift+kółkiem, albo
WYSOKOSC w panelu): od 512 pod ziemią do 400 nad nią; `Home` stawia go z powrotem na ziemi. Wagony i
szyny zostają na torach, a kilka jednostek i dział gra zawsze stawia na ziemi (wiersz stanu to powie).

### 4. Główna linia

**Tory** (klawisz 3). Kliknij, żeby zacząć odcinek: na końcu szyny, na środku prostej szyny albo
gdziekolwiek. Drugie
kliknięcie kładzie tor w stronę kursora i kończy odcinek: **jedną szynę**, gdy kursor jest blisko
początku, a dalej - cały **ciąg** prostych i łuków. Kolejne kliknięcie zaczyna nowy odcinek i łapie
się końca szyny w promieniu 20 px, więc dalszy ciąg to tylko jedno kliknięcie więcej. Prawy przycisk
(albo `Esc`) anuluje zaczęty odcinek, a kliknięcie kółkiem usuwa szynę pod kursorem (`Ctrl+Z` ją
przywraca).

Podgląd zawsze pokazuje szyny, które położy kliknięcie. Narzędzie kładzie to, co klikniesz: na innym
torze, przez jego styki, ślepy koniec, ostry skręt. Nie położy tylko siódmej szyny w jednym punkcie
(gra pozwala na sześć): jej końce są wtedy **czerwone**, a wiersz stanu mówi dlaczego. Szyny, która
już dokładnie tam leży, nie kładzie drugi raz (wiersz stanu mówi, ile ich tam już było).

**Gdy odcinek idzie inaczej, niż chciałeś.** Między tymi samymi dwoma kliknięciami jest często kilka
dróg z tyloma samymi szynami: najpierw skręt, potem prosto, albo odwrotnie, albo drugi łuk. Gdy odcinek
jest zaczęty, **R** pokazuje w podglądzie następną z nich, a **E** poprzednią; wiersz stanu mówi
"droga 2 z 3". Kliknięcie kładzie tę, którą widać. Gdy pierwsza droga skończyłaby się przy szynie bez
połączenia, a inna łączy się tam z nią, ta inna jest pierwsza.

Dobrze wiedzieć:

- Krok to 71 x 50 px albo jego połowa (siatka torów).
- Skręca się zawsze przez **łuk**, bo prosta szyna nie łączy się wprost ze skośną. Ostrzejszy skręt
  zostanie położony, ale pociągi będą w tym miejscu zawracać.
- **Rozjazd**: zacznij nową linię w punkcie istniejącej. Odgałęzienie to prosta szyna i łuk o tym
  samym środku - **rozjazd Y**, jak w misjach.
- **Skrzyżowanie**: połóż linię w poprzek dowolnego toru, także przez punkt, w którym stykają się jego
  szyny. Pociągi przez nie przejadą, ale nie skręcą tam na drugi tor. Siatkę opisuje strona 23 pomocy.
- **Odgałęzienie w pół szyny**: kliknij środek prostej szyny, żeby tam zacząć. Nowa linia idzie dalej
  wzdłuż tej szyny w którąś stronę albo odbija z niej łukiem i się z nią łączy - gra łączy szynę, która
  zaczyna się w środku innej w jej kierunku.
- **Tory obok siebie.** Linie mogą leżeć jeden krok siatki od siebie: 25 px między liniami wschód-zachód,
  35,5 px między liniami północ-południe, około 20 px między skośnymi. Przy takim odstępie na prostym
  odcinku nie zmieści się żaden przejazd: przejście na sąsiedni tor to dwa łuki (zjazd i powrót do tego
  samego kierunku), a dwa łuki przesuwają linię o dwa kroki (50 px wschód-zachód, 71 px północ-południe, około 41 px na skos). Tam,
  gdzie linie skręcają, wystarczy jeden łuk: zacznij go na zewnętrznej linii pół szyny przed łukiem
  (na środku jej szyny) i skończ na skośnej wewnętrznej linii, albo przedłuż skośną wewnętrznej linii
  za łuk i odbij z jej środka na zewnętrzną. Przy odstępie dwóch kroków przejazd zmieści się wszędzie.

**Styki.** Dwie szyny łączą się tylko tam, gdzie ich końce spotykają się na tej samej wysokości,
zwrócone do siebie. Tor może więc wyglądać na połączony, choć nie jest. W narzędziu Tory każdy koniec
toru ma mały znak:
- **żółty** - zwykły koniec: bocznica, linia za krawędzią mapy,
- **czerwony** - tor wygląda na połączony, ale nie jest, albo pociągi mogą tu tylko zawrócić: koniec
  kilka pikseli od innej szyny, szyny stykające się na dwóch wysokościach albo pod kątem, V (dwie
  szyny z jednego punktu i nic dalej), koniec, który tylko dotyka boku innej szyny.

Znaki pokazują, gdzie pociągi naprawdę pojadą dalej, a nie tylko jak tor wygląda. Trzeci wiersz stanu
je liczy.

Gdy kładziesz linię, koniec podglądu jest **zielony** tam, gdzie kliknięcie połączy się z torem, a
**pomarańczowy** tam, gdzie skończy się przy szynie bez połączenia; wiersz stanu mówi dlaczego.
**PRZYCIAGANIE: WL.** w rzędzie (domyślnie) kładzie ostatnie szyny takiego kliknięcia od nowa, tak żeby
koniec trafił w pobliski koniec szyny - albo w środek prostej szyny, wzdłuż niej - i się z nim połączył;
podgląd to pokazuje. Celuje tylko w koniec szyny, który wskazujesz (albo równie bliski kursora), nigdy w
linię obok, a kliknięcie prosto w szynę łączy się z nią, nawet gdy odcinek skończyłby się tuż obok. **WYL.** kładzie szyny dokładnie tak, jak klikniesz - dla torów, które mają zostać osobno.

Podpowiedź przy kursorze w narzędziu Tory nie zasłania torów: staje po tej stronie kursora, gdzie nie
przykrywa szyn, a gdy szyny są z każdej strony, nie pojawia się (to samo mówi wiersz stanu).

Menu → **SPRAWDZ TORY** prowadzi po kolei przez miejsca do sprawdzenia: kamera staje na każdym, wokół
jest żółty pierścień, a wiersz mówi, co jest nie tak. `J` - następne, `Shift+J` - poprzednie, `Esc` -
koniec. Gdy nie ma czego sprawdzać, okienko na środku ekranu mówi, że tory są w porządku. Podsumowanie
jest na stronie 33 pomocy. Najpierw odsłania szyny, które zakrywa obraz terenu (widać tylko końce
podkładów): obraz schodzi pod nimi w dół, jedno cofnięcie. Edytor robi to sam po położeniu torów,
kształtowaniu terenu albo wodzie przy szynach.
*(wersja testowa)* Mówi też o linii jednokierunkowej, której końców nie łączy tor, i o przyjeździe, przy którego wjeździe
nie ma toru, a kamera staje przy pierwszym z nich: gra taką linię albo przyjazd pomija (pociąg nie
przyjeżdża, poziom startuje normalnie). Połóż tam tor albo usuń linię czy przyjazd; zapis mapy mówi o
tym także w wierszu stanu.

Główną linię połóż jak w misjach: **zza zachodniej krawędzi** (przewiń widok nad siatkę) przez mapę,
żeby pociągi przyjeżdżały i odjeżdżały poza zasięgiem wzroku. Potem zrób bocznicę na fabrykę:
odgałęzienie od linii przez Y i prosty odcinek zakończony **ślepym końcem**.

Rząd nad paskiem zaczyna się od dwóch trybów narzędzia Tory: **KLADZ TORY** i **MALUJ PODSYPKE** (o nim
niżej). W trybie KLADZ TORY wybierasz dwie rzeczy, obie na obrazkach:
- **SZYNA** - same szyny: zwykłe, bagienne (cienkie, bez podkładów) albo lodowe (na lekkich kozłach),
  całe albo zniszczone,
- **POD NIMI** - to, co leży pod szynami: nic, podsypka (łąka, lód, wulkan, pustynia), drewniane
  podpory bagna albo most (łukowy, ceglany albo przęsło).

Oba wybory łączysz dowolnie: zwykłe szyny na podporach, gołe szyny bagienne, bagienne na podsypce.
Obrazki (podsypki i podpory z kawałkiem szyny na wierzchu) i podgląd pokazują, co dostaniesz.

Za SZYNA jest **KOLOR** *(wersja testowa)*: kolor szyn wybranych w SZYNA, jako małe kwadraty - kolor gry i
gotowe kolory (ciemny kamień, popiół, piasek, rdza, mech; mysz nad kwadratem podaje nazwę), używany w
ramce - oraz **WLASNY...**, który otwiera czerwony, zielony i niebieski z `-` / `+`. To to samo
ustawienie co **KOLOR RODZAJU** w panelu położonej szyny: bierze je każda szyna tego rodzaju na mapie, oba
miejsca zawsze pokazują to samo, a obrazki SZYNA pokazują każdy rodzaj w jego kolorze.

- Linia na podporach stoi nad ziemią jak linie bagienne w misjach, a zaczęta nad wodą stoi nad wodą.
- Kliknięcie w koniec szyny prowadzi tor dalej od tego miejsca: narzędzie kładzie to, co masz wybrane,
  bez względu na to, z czego jest tor, do którego się dołączasz.
- Gdy pod szynami jest most, jego kawałki idą pod proste odcinki, połączone końcami, a szyny leżą na
  pomoście. Łuki i rampy zostają bez mostu (wiersz stanu podaje, ile ich jest). Rząd pokazuje wtedy
  też **WYSOKOSC** mostu, jak w narzędziu Mosty. Most na wysokości toru widać tam, gdzie pod szynami
  jest dolina albo woda. Szyny razem z mostem to jedno cofnięcie.
- `V` przełącza sześć zwykłych rodzajów (zwykłe na podsypce, bagienne na podporach, lodowe i
  zniszczone), a wiersz stanu nazywa wynik. `B` włącza i wyłącza podsypkę pod nowymi szynami, z jej
  rodzajem.

W rzędzie ustawiasz też, czy szyny idą w górę, płasko czy w dół. Po `PgUp` / `PgDn`, Shift+kółku albo
Ctrl+kółku każda kolejna szyna wznosi się albo opada o stopień względem poprzedniej, dopóki tego nie
zmienisz; tabliczka na końcu linii pokazuje poziom, na który wejdzie następna szyna. Tak robi się rampy
na wyższy teren. Każda rampa to 11 poziomów, a wiersz stanu pokazuje poziom.

Szyny na ziemi mają teren tuż nad sobą: wzgórze na ich drodze zostaje ścięte do ich wysokości. Rampa
albo podniesiona linia zostawia teren pod sobą taki, jaki był, i stoi na podsypce, która wygląda jak
nasyp. Możesz to zmienić w rzędzie **TEREN POD WZNOSZACYMI SZYNAMI** (albo klawiszem `G`). Przy
**LAGODNIE** albo **OSTRO** teren pod wznoszącymi się szynami zostaje podniesiony, z szerokim albo
krótkim stokiem; cofasz to razem z szyną. Linię na wzgórze najpierw wprowadź po rampach, potem podnieś
teren wokół jej końca i wyrównaj go, zaczynając na torze.

Szynę usuwa kliknięcie kółkiem, `Del` albo narzędzie Usun. Shift+klik narzędziem Usun usuwa cały
odcinek.

**Podsypka.** Pod każdą szyną leży podsypka, jak w większości misji. Nowe tory dostają tę wybraną w
**POD NIMI** (łąka, lód, wulkan, pustynia albo brak); `B` ją włącza i wyłącza, a rodzaj zostaje.

Żeby podmienić podsypkę pod gotowym torem, np. zwykłą na wulkaniczną, wybierz **Tory** → **TRYB:
MALUJ PODSYPKE** → **KLADZIE: OBIEKTY**. Kliknij obrazek podsypki w rzędzie i przeciągnij wzdłuż szyn.
Szyny, których sięga pędzel (pokazują je kropki), dostają nową podsypkę. Żeby podsypkę zabrać, wybierz
**BRAK**, pierwszy wybór w **RODZAJ**, i przeciągnij wzdłuż szyn (kropki robią się czerwone): podsypka
spod pędzla znika, więc kawałek toru może znów zostać bez niej. Przeciąganie prawym przyciskiem (albo z
Shiftem) robi to samo, jakikolwiek rodzaj jest wybrany; jedno przeciągnięcie to jedno cofnięcie.
**POD CALA MAPA** podmienia ją pod każdą szyną naraz, a z BRAK zabiera ją spod wszystkich. Nic nie
zostaje luzem na ziemi, a obraz terenu jest nietknięty. **WYROWNAJ TEREN POD NIMI** kładzie teren pod
każdą szyną na wysokości szyn, trochę szerzej niż tor, tak jak dostają go nowe tory: podsypka z
poszarpanym brzegiem albo wystająca na łukach jest po tym równa. Jedno cofnięcie. Jeśli zabieranie nic nie znajduje, to
podsypka jest tam wmalowana w teren: zabierzesz ją w **KLADZIE: PAS**.

Podsypka wybrana w palecie (temat **KOLEJ**) albo w rzędzie dekoracji to zwykła dekoracja (zob.
„Ozdoby”). Malowanie terenu maluje już tylko tekstury.

**KLADZIE: PAS** działa inaczej: wmalowuje pas żwiru w obraz terenu pod szynami, nad którymi przejdzie
pędzel. Tak zrobiły to trzy misje, zamiast kłaść obiekty. Ustawiasz **RODZAJ**, **SZEROKOSC** (28 px,
jak w misjach), **ROZMIAR**, **SILA** i **KRAWEDZ**. Pas idzie wzdłuż łuków, rozjazdów i ramp, a
podsypka tych szyn zostaje. Prawy przycisk albo przeciąganie z wybranym **BRAK** przywraca oryginalny
obraz, Alt+klik pobiera rodzaj, a **POD CALA MAPA** maluje pas pod każdą szyną mapy naraz (z BRAK
przywraca oryginał pod wszystkimi). Jedno pociągnięcie to jedno cofnięcie.

![Podsypka pod rozjazdem](img/paint-bed-pl.jpg)

### 5. Przyjazdy pociągów

**Przyjazdy pociagow** (na listwie) otwiera panel z pociągami, które w czasie misji wjeżdżają na mapę:
pociąg gracza na start, posiłki, fale wroga. Najpierw widzisz ich listę, każdy przyjazd w dwóch
wierszach zwykłych słów („1. NASI, WJAZD 1: Lokomotywa + WAGONY: 1”, „NA POCZATKU, RAZ”). Kliknięcie
otwiera przyjazd, a **KOPIUJ n** i **USUN n** działają na ostatnio otwartym.

Jak dodać przyjazd *(wersja testowa; w v0.2.14 + NOWY od razu tworzy nowy przyjazd)*:
1. Kliknij **+ NOWY**. Okno usuwa się na bok, a mapa czeka na wjazd.
2. Kliknij punkt toru jego wjazdu, na linii za krawędzią. (Esc albo prawy przycisk wracają i nic nie
   dodają.)
3. Pojawiają się pociągi autorów: kliknij jeden albo **WLASNE WAGONY...**, żeby złożyć skład wagon po
   wagonie.
4. Przyjazd jest na liście - pociąg naszych, na początku, raz. Otwórz go, żeby zmienić, kto przyjeżdża,
   kiedy, jak często i co robi. Ctrl+Z znów go zabiera.

*(wersja testowa)* Otwarcie tego panelu, Ustawień misji, panelu fabryki, Menu, Pomocy albo Sprawdz tory odkłada
obiekt do stawiania: pasek wraca do narzędzia Zaznacz, a obiekt wybierasz znowu, kiedy będzie
potrzebny.

![Lista przyjazdów](img/arrivals-pl.jpg)

Otwarty przyjazd ma po wierszu na każdą sprawę (nowy to pociąg naszych, który jedzie do punktu):

- **KTO** - nasi, wróg, neutralni albo piraci.
- **SKLAD** - wagony w kolejności pociągu. Z lewej są przyciski dla całego pociągu: **+ WAGON** dodaje
  wagon z palety Pojazdy na koniec, a **SZABLON...** pokazuje listę składów autorów z nazwami.
  Kliknięcie wagonu go wybiera (drugie odznacza), a z prawej są wtedy jego przyciski: **< n >** przesuwa
  go (n to jego miejsce), **+ ZA NIM** dodaje wagon tuż za nim, **USUN** go zabiera. Przytrzymaj wagon
  (albo **+ WAGON** czy **+ ZA NIM**), a nad nim otworzą się jednostki; puść przycisk na jednej, żeby
  wstawić ją w miejsce wagonu albo dodać. Lokomotywa może stać w dowolnym miejscu składu.
- **WJAZD** - kliknij **WSKAZ**, a potem główną linię **za zachodnią krawędzią**, co najmniej dwa wagony
  od końca toru. Tam pociąg powstaje, wagon za wagonem, i rusza, gdy jest cały. Jeśli na wjeździe nie
  ma świateł, cały pociąg stoi za nim.
- **KIEDY** - **NA POCZATKU**, **PO** jakimś czasie, **GDY GRACZ NIE MA POCIAGU** albo **GDY GRACZ
  ZAPLACI** podaną kwotę. Dwa ostatnie mają jeszcze **NIE WCZESNIEJ NIZ** po jakimś czasie. *(wersja testowa)* Na mapie,
  na której wagon do dowiezienia zostawia ładunek (WARUNKI, **PRZYWIEZ WAGON**: **GDY ZNISZCZONY** - **LEZY**), jest też
  **GDY LADUNEK UPUSZCZONY**: przyjazd przybywa raz za każdym upuszczeniem ładunku (**ZA KAZDYM RAZEM**).
- **POWTORZ** - **RAZ**, ileś **RAZY** albo **BEZ KONCA**, **CO** tyle sekund.
- **POTEM** - pociąg naszych, neutralnych i piratów **STOI**, **JEDZIE DO PUNKTU** albo **PATROLUJE**
  między dwoma punktami. Pociąg wroga **ATAKUJE**, **PILNUJE PUNKTU** albo **PATROLUJE** (robi to AI
  gry). Punkty wskazujesz przyciskiem **WSKAZ** na torze, poza główną linią. *(wersja testowa)* Gdy na
  mapie jest ładunek, pociąg każdej armii może też dostać **ZABIERA LADUNEK**: jedzie tam, gdzie ładunek leży, i
  zabiera go, jeśli ma wagon naprawczy z miną. Gdy ktoś inny zabierze go pierwszy, pociąg wroga
  przechodzi do AI i atakuje, a pozostałe stają.
- **KOMUNIKAT** u góry po prawej: **TAK** albo **NIE** - czy gra ogłosi „przybyły posiłki” (dla naszych
  i wroga).

Pasek nad tytułem pokazuje prawdziwy problem razem z przyciskiem, który go naprawia:
- brak wjazdu - **WSKAZ WJAZD**,
- brak świateł na wjeździe - **POSTAW SWIATLA** stawia parę semaforów w pierwszym miejscu na mapie i
  ich linię, która wpycha pociąg (linia wjazdu i jej światła to jedno, jak w misjach),
- światła na drodze, ale bez linii do nich - **LINIA DO SWIATEL**,
- brak lokomotywy w składzie albo brak punktu.

Fala czeka, dopóki na torze jej wjazdu stoi pociąg *(wersja testowa; w v0.2.14 wstrzymuje ją każdy
pociąg blisko wjazdu)* - pociąg na sąsiedniej linii jej nie wstrzymuje, więc dwa
przyjazdy na początku na dwóch równoległych wjazdach przyjeżdżają razem. Mapa zapisana przed 10.12.2026 nadal
czeka na każdy pociąg blisko wjazdu, dopóki nie zapiszesz jej znowu w edytorze. Do listy wracasz strzałką na dole po lewej, `Esc` albo
prawym przyciskiem. Kliknięcie wjazdu albo punktu na mapie otwiera jego przyjazd. Wjazd przeciągnięty
narzędziem Zaznacz przesuwa się po torze, a każdy przyjazd z niego przybywa z miejsca, gdzie go puścisz.
Każdą zmianę cofa `Ctrl+Z`.

Mapy ze starszej wersji zachowują posiłki i pociągi startowe wroga ze swojego skryptu (widać je jako
znaczniki na torze; kliknięcie znacznika otwiera ten panel), dopóki w panelu nie wybierzesz **PRZESTAW
NA PRZYJAZDY**. Wtedy pociągi startowe stają na mapie jako zwykłe pociągi z rozkazami (patrol albo
atak), które edytujesz jak każdy pociąg.

### 6. Fabryka, punkt naprawczy, linie jednokierunkowe i semafory

**Fabryka** (klawisz 5) i **Punkt naprawczy** (klawisz 6) stają tam, gdzie stawiali je autorzy, a
podgląd pokazuje gdzie. Z dala od toru albo z Shiftem zostają pod kursorem, bez linii.

- **Fabryka** staje na **ślepym końcu bocznicy**, wyjazdem na zewnątrz. Dostaje swoją **linię
  wyjazdu**: linię jednokierunkową wzdłuż bocznicy i czerwony semafor przy niej. Zbudowane wagony
  pojawiają się w fabryce i ta linia je wypycha.
- **Punkt naprawczy** staje na **prostym odcinku** toru, wzdłuż niego, jak brama. Dostaje linię
  jednokierunkową przez siebie i swoje semafory. Pociągi są przez niego przepychane, a każdy wagon
  zostaje naprawiony. `R` albo `E` (albo **OBROT: ZAWROC** w jego panelu) zawraca go na torze: linia
  biegnie wtedy w drugą stronę, a semafory zamieniają się miejscami.

Przeciągnięty budynek przenosi się razem z linią i semaforami na najbliższe właściwe miejsce
(upuszczony z dala od toru albo z Shiftem - tam, gdzie go upuścisz). Usunięcie budynku usuwa też jego
linię i semafory.

Jego semafory to te na końcach jego linii, po jednym na końcu, w jego kolorze, zwrócone do jego
pociągów - także przesunięte bliżej albo wzdłuż linii i także w mapie wczytanej z pliku. Każdy inny
(odsunięty daleko, w innym kolorze, obrócony w drugą stronę, drugi na tym samym końcu) do budynku nie
należy i zostaje tam, gdzie go postawiłeś.

Jego linia to ta, którą zrobił dla niego edytor, albo linia, która przez niego biegnie: z fabryki od
jej ślepego końca albo przez tor punktu naprawczego. Na przykład linia wyjazdu z końcem przeciągniętym
na drugą odnogę rozjazdu, żeby pociągi wyjeżdżały tamtędy. Taka linia liczy się w grze jako linia
budynku (jego pociągi, przejęcie), ale przesunięcie albo usunięcie budynku zostawia ją na miejscu, z
jej semaforami. Budynek, przez który biegnie linia, nie dostaje drugiej. Panel linii ma wiersz
**BUDYNKU: TAK / NIE** (`B`); NIE robi z niej linię niczyją.

W misji otwartej bez zmian linie należą do skryptu misji i przesunięcie budynku żadnej nie zmienia.
Najpierw zapisz misję pod nową nazwą.

**Bloker** (kozioł oporowy, w grupie KOLEJ we Wszystkich obiektach) stawiasz swobodnie i obracasz
`R` / `E` jak każdy obiekt. Ustaw go sam na końcu toru.

**Linie jednokierunkowe** (**Linia jednokierunkowa**, klawisz 4). To linia na torze, na którą żaden
pociąg nie wjedzie pod prąd. Tak misje oznaczają wjazd na mapę, wyjazd, fabryki i punkty naprawcze.

Kliknij jej początek, a potem koniec na torze. Na mapie linia ma kreskę na początku i strzałki w
stronę, w którą biegnie; mysz nad nią mówi, co robi, a wiersz stanu opisuje zaznaczoną. Zaznaczysz ją
też narzędziem Zaznacz, klikając kreskę albo strzałkę; prawy przycisk otwiera jej panel. Na
zaznaczonej linii `T` włącza albo wyłącza pchanie, `R` ją odwraca, `S` stawia jej semafory, `B` robi z
niej linię jej budynku albo niczyją, a `Del` ją usuwa.

Przeciągnij kreskę albo strzałkę, żeby przenieść ten koniec na inny punkt toru; semafory idą razem z
nim. Jeśli od drugiego końca nie prowadzi tam tor, linia zostaje taka, jaka była. Zrób dwie linie:

- **wjazd na mapę** - od końca głównej linii za krawędzią do środka mapy, z pchaniem. Jeśli zrobił go
  już przycisk **POSTAW SWIATLA** w przyjeździe (krok 5), to już jest,
- **wyjazd z mapy** na drugim końcu - krótki, skierowany w głąb mapy, bez pchania. Dzięki niemu żaden
  pociąg nie wyjedzie poza mapę.

**Semafory** (klawisze 8 - zielony, 9 - czerwony) są tylko znakami. Pokazują kierunek linii
jednokierunkowych i stoją obok toru, po prawej stronie pociągów, na które patrzą, jak w misjach.
Semafor staje po tej stronie toru, którą wskażesz (`R` / `E` albo Ctrl+kółko: po drugiej), a
postawiony `R` / `E` przenoszą na drugą stronę, do pociągów jadących w przeciwnym kierunku. Dla których
jest, mówią wiersz stanu i jego panel (DLA POCIAGOW). `T` zmienia kolor.

Postawiony semafor od razu dostaje własną linię jednokierunkową, tak jak semafory w misjach. Podgląd
ją pokazuje:
- **zielony** wpuszcza pociągi, na które patrzy. Jego linia biegnie od nich i przepycha je obok niego;
  podgląd rysuje ją na zielono,
- **czerwony** zatrzymuje je przy sobie. Jego linia biegnie zza niego i pod prąd nie da się nią
  jechać; podgląd rysuje krótki czerwony znak przed nim, kończący się przy nim.

Zielony i czerwony naprzeciw siebie, po dwóch stronach toru, dzielą jedną linię. Postawione tam, gdzie
wchodzi główna linia, robią wjazd na mapę. Obrót, `T` albo przesunięcie zmieniają linię semafora, a
usunięcie semafora ją usuwa (chyba że ma ją jeszcze drugi z pary). Semafor postawiony przy końcu innej
linii należy do niej i własnej linii nie dostaje. `L` (zielony) i `Shift+L` (czerwony) dają jednak
zaznaczonemu semaforowi własną linię, a wiersz LINIA w jego panelu ją zabiera (BRAK).

**Co buduje fabryka.** Kliknij fabrykę prawym przyciskiem i wybierz **CO BUDUJE...**. Dla twojej
fabryki (i neutralnej, której lista będzie twoja, gdy ją zdobędziesz) kliknij jednostki, które może
budować. Zachowują kolejność i klawisze gry F1-F12, `[` i `]`. Dla ostatnio klikniętej **NA LISCIE**
ustawia, od kiedy jest na liście (od początku albo po czasie), a **NAJWYZEJ** - ile takich gracz może
mieć.

W grze widać to w panelu fabryki. Wagon z limitem ma licznik w lewym dolnym rogu ikony (`1/2`: jeden
z dwóch dozwolonych jest na mapie albo w kolejce), a po wyczerpaniu limitu jest szary. Wagon, który
dojdzie do listy później, stoi za pozostałymi, szary, z pozostałym czasem (`1:30`). Podpowiedź pod
kursorem mówi to samo słowami.

**Plan fabryki, czyli co buduje ze skryptu.** Fabryka wroga pokazuje pociągi, które buduje jego AI (AI
ma tylko wróg). Twoja, neutralna albo piracka fabryka ma drugą zakładkę, **BUDOWANE POCIAGI**: pociągi,
które każe jej zbudować skrypt mapy. Lista i ekran każdego pociągu wyglądają jak w panelu przyjazdów:
- **POCIAG** - jego wagony po kolei (lokomotywa może być gdziekolwiek), **+ WAGON** i **SZABLON...**
  z pociągami autorów,
- **KIEDY** - **O CZASIE**, **PO INNYM** (tyle po zrobieniu pociągu, który jest przed nim na liście)
  albo **GDY** zachodzi warunek, np. gracz ma mniej pociągów niż n, ale nie przed podanym czasem,
- **POWTORZ** - raz, n razy albo bez końca, co tyle - **PO OSTATNIM** albo **PO STRACIE**,
- **POTEM** - pociąg wroga atakuje, pilnuje punktu albo patroluje, a pozostałe stoją, jadą do punktu
  albo patrolują.

Pociąg twój, neutralnych albo piratów powstaje wagon po wagonie, niezależnie od listy fabryki. Dzieje
się to, gdy fabryka jest wolna, a jego strona ma pieniądze na następny wagon (cena jest pod każdym).
Musi też być wolny **wyjazd** fabryki: na jej linii wyjazdowej ani tuż za jej końcem, tam gdzie wyjedzie
nowy pociąg, nie może nic stać. Lista mówi wtedy **POCIAG NA JEJ WYJEZDZIE: PLAN CZEKA**. Pociągi
zaparkowane obok fabryki nie przeszkadzają. Mapa zapisana przed v0.2.13 ma swój stary skrypt, który
czekał, gdy jakikolwiek pociąg stał blisko fabryki - dopóki nie zapiszesz jej znowu w edytorze.

Wróg buduje po jednym pociągu, gdy atakuje mniej jego pociągów, niż pozwala **AI...**. W **AI...** są
pozostałe ustawienia wroga od autorów, każde z linijką opisu:
- czy stracony pociąg startowy jest budowany na nowo i po jakim czasie,
- wypady pociągów startowych, od kiedy są i ile trwają,
- mądry atak,
- czy jego działa strzelają do pociągów neutralnych (**POCIAGI NEUTR.: STRZELA**, **GDY OBERWIE** albo
  **NIGDY**; *wersja testowa: NIGDY, strona WROG i wartość pojedynczego pociągu - w v0.2.14 tylko STRZELA
  i GDY OBERWIE, w oknie AI...*). STRZELA: same, do każdego pociągu neutralnych w zasięgu. GDY OBERWIE
  (domyślnie): dopiero gdy zacznie się między nimi walka - jego pocisk trafi uzbrojonego neutralnego,
  który odpowie. NIGDY: wcale, nawet do pociągu neutralnych, który do niego strzela; wybuch obok pociągu
  neutralnych nadal go rani. To samo ustawienie jest też na stronie **WROG** Ustawień misji, więc ma je
  także mapa bez fabryki wroga; to jedno ustawienie, pokazane w dwóch miejscach. Pojedynczy pociąg
  neutralnych może mieć własne zamiast mapowego: panel każdego jego wagonu (prawy klik) ma **WROG: JAK
  MAPA / STRZELA / GDY OBERWIE / NIGDY**, jedną wartość dla całego pociągu - konwój, którego wróg nigdy nie
  rusza, na mapie, gdzie strzela do innych, albo ten jeden pociąg, na który poluje. Pociąg zbudowany
  znowu w fabryce po stracie ma wartość mapy.

  ![Strona WROG w Ustawieniach misji, POCIAGI NEUTR.: NIGDY](img/mission-enemy-pl.jpg)

Wszystko poza jednym pociągiem o podanym czasie wymaga mapy z przyjazdami (starszą mapę przestawisz
przyciskiem PRZESTAW w panelu przyjazdów).

![Plan fabryki wroga](img/factory-plan-pl.jpg)

### 7. Wróg

- **Fortyfikacja** (klawisz 7, wroga) staje **na torze** - to brama, przez którą przejeżdżają pociągi.
  Sama obraca się z działami wzdłuż toru, na prostych, skosach i łukach, do najbliższego z ośmiu
  kierunków, jak fortyfikacje w misjach. Przy stawianiu `R` i `E` obracają ją na drugą stronę, a
  postawioną obrócisz w każdym kierunku `R`, `E` albo Ctrl+kółkiem. Kopalnia obraca się tak samo.
  Fortyfikacja jest od razu uzbrojona; w jej panelu (prawy przycisk) ustawiasz działo albo rakiety w
  każdym gnieździe. Samej fortyfikacji nie da się zniszczyć, jej działa tak.
- **Wszystkie obiekty** (klawisz 0) otwiera paletę z obiektami gry podzielonymi na 16 tematów: LAKA,
  LAS, PUSTYNIA, LOD, WULKAN, BAGNO, PARK, PIRACI, MIASTO, PRZEMYSL, KOLEJ, „FLAGI, SKRZYNIE”, WRAKI,
  „JEDNOSTKI, ISTOTY”, EFEKTY i INNE. Każdy obiekt jest w jednym temacie (dekoracja - w temacie swojego
  terenu), także taki, którego nie ma w żadnej misji. W **INNE** jest to, co nie pasuje do żadnego
  terenu: zielone metalowe zakłady bagienne, biały pałac, słupy ziemi, kamienia i minerałów.

  Kliknij obiekt, a potem postaw go na mapie. Żeby go znaleźć, pisz przy otwartej palecie jego numer
  VID albo część nazwy (Backspace cofa literę): strona pokaże to, co pasuje, `Enter` weźmie pierwszy, a
  `Esc` czyści szukanie. Wiersz **ARMIA** pod ikonami ustala, czyj będzie obiekt: JAK W MISJACH,
  NASI, WROG, NEUTRALNI albo PIRACI (paleta Pojazdy zaczyna od naszych). `K` przy stawianiu robi to
  samo.

  Warto wiedzieć:
  - Są w niej **kopalnia** (jedno gniazdo na działo; staje na torze jak fortyfikacja, tak jak 29 z 30
    kopalń w misjach), cytadela, mury, budynki i roboty.
  - *(wersja testowa)* Są w niej też osobno **wieża z działem** i **wieża rakietowa** fortyfikacji (PRZEMYSL) oraz
    **piracka wieża rakietowa** cytadeli (PIRACI). Postawiona przy wolnym gnieździe fortyfikacji, kopalni
    albo cytadeli wchodzi w to gniazdo, tak jak z panelu budowli; gdzie indziej albo z Shiftem stoi
    sama: kliknięcie zaznacza ją samą, ma własny panel, sama się przesuwa, obraca i kopiuje, a w grze
    strzela do wroga jak wieża fortyfikacji.
  - Nie ma w niej latarni dziennej i nocnej, zniszczonej fabryki ani zjeżdżającego arktycznego
    szczura: te gra robi sama. Latarnia z tematu KOLEJ świeci w nocy.
  - **Arktyczny szczur** z palety chodzi i zjeżdża po zboczu w kółko, jak szczury z misji 16. Jego
    trasa zaczyna się tam, gdzie go postawisz, i idzie za nim. Najlepiej wygląda na oblodzonym wzgórzu.
  - Ceglany łuk mostu i przęsło kratowe z `N` (NA TOR) trafiają pod szyny, jak biały łuk z misji.
  - Słupy ziemi, kamienia i minerałów ustawiają siatkę na 50 px, więc z `Ctrl+G` staną jeden przy
    drugim, a `Q` daje każdemu losowy wygląd.
  - Efekt, którego przy edycji nie widać, ma w palecie ikonę z niebieskim znacznikiem edytora i swoim
    numerem VID.
  - **Rurociąg** (PRZEMYSL) kładzie się linią: przeciągnij od jej początku do końca. Linia zaczęta na
    końcu poprzedniej idzie od niego dalej, więc zakręt to kilka linii jedna po drugiej.
  - **Wrak** (spalony wóz albo wagon) postawiony albo przeciągnięty przy szynie staje na torze, wzdłuż
    niego, jak w misjach (`R` go odwraca); gdzie indziej zostaje tam, gdzie go postawisz. W grze pociąg
    najeżdża na wrak i go miażdży, więc wrak go nie zatrzyma.

  ![Wszystkie obiekty](img/editor-palette-pl.jpg)

- **Cytadela** (PIRACI) staje nad **ukośnym torem**, razem z wieżą, kratą w każdej z czterech bram
  i świdrami, jako jeden obiekt. W grze, dopóki stoi jej wieża, brama zatrzymuje i rani wszystko, co
  podjedzie blisko z którejkolwiek strony, a nie należy do armii wieży - także neutralne pociągi, ale
  twoja cytadela je przepuszcza - i wszystkie
  cztery kraty podnoszą się i opadają. Bez wieży jest niegroźna. Cytadela ze starszej mapy dostaje dwie
  brakujące kraty z panelu (UZUPELNIJ BRAKUJACE).
- **Charybda** (BAGNO) staje **na torze**, tak że tor biegnie przez jej paszczę; oko, zęby i działa to
  jeden obiekt. Wciąga pociągi innych armii, które ją mijają, a twoje zjada. Jej działa śpią, dopóki jej
  nie zranisz. Żeby ją zniszczyć, zabij jej oko.
- **Gniazdo much** (JEDNOSTKI, ISTOTY): w jego panelu wybierasz **ZIELONE, FALAMI** (fale zielonych
  much) albo **SZARE, NA STRAZY** (szare muchy, gdy twoje pociągi podjadą blisko, a cały rój, gdy
  zniszczysz gniazdo).
- **Mina** (JEDNOSTKI, ISTOTY) staje na punkcie toru, w armii wybranej w wierszu palety. Edytor
  podpisuje każdą minę jej armią (MINA: WROG). W grze minę widzi tylko jej armia. Pociąg innej armii
  ją odpala, a jej własne pociągi zatrzymują się przed nią (gdy mapa ruszy, mina zamyka im swój punkt
  toru). Wiersz **SZANSA** w jej panelu mówi, jak często mina jest na miejscu, kiedy poziom się zaczyna:
  ZAWSZE, 1 NA 3, 1 NA 2 albo WLASNA, z procentem w wierszu PROCENT (- + po 5, z Shiftem po 1). Każda mina
  losuje sama, te, które przegrają, znikają, zanim ktokolwiek je zobaczy; skryptu nie trzeba pisać,
  edytor dopisuje losowanie przy zapisie. Podpis na mapie pokazuje szansę (MINA 1 NA 2: WROG).
  *(wersja testowa)* Mina z moda (typ, który bierze zdarzenia skryptu miny) też jest dla edytora miną: przyciąga się do toru,
  dostaje podpis MINA i wiersz SZANSA, a jej szansa jest losowana tak samo.

- **Pociągi.** **Pojazdy** z listwy otwierają wagony: lokomotywy, wagony bojowe, zaopatrzenie (wóz z
  amunicją, pojazd naprawczy, cysterny), wagony cywilne i przeszkody. Rząd nad paskiem pokazuje je
  wszystkie, grupa po grupie. Strzałki przewracają strony, `[` `]` przechodzą po kolei, a napis podaje
  grupę wybranego wagonu i jego numer, np. WAGONY BOJOWE 5 / 23. Do tych grup trafiają też wagony z modów.
  Przykładowy mod `gear-car` (w `examples\mods`, skopiowany do folderu `mods` gry) dodaje do zaopatrzenia
  **platformę z zębatką**: platformę ze złotą zębatką, którą wróg ukradł w kampanii. Gdy zginie, zębatka
  przepada w błysku; strona WARUNKI w Ustawieniach misji może z jej dowiezienia zrobić cel misji.

  Wagon staje na torze pod kursorem (gdy blisko są dwa tory - na bliższym), a postawiony blisko końca
  pociągu na tym samym torze (tuż przy ostatnim wagonie, prawie na styk) albo tuż obok jego ostatniego wagonu
  dołącza się do niego. *(wersja testowa; w v0.2.14 tylko do pociągu armii wybranej dla wagonu)* Przy
  armii zostawionej na **JAK W MISJACH** wagon wchodzi do pociągu w jego armii, cokolwiek
  dają mu misje (Nuclear Mortar za twoją lokomotywą jest twój); przy armii wybranej przez ciebie (wiersz **ARMIA**,
  `K`, znacznik na pasku) dołącza tylko do pociągu tej armii, a przy pociągu innej armii stoi osobno, w wybranej
  armii. Zrób pociąg wroga: wybierz **WROG** w wierszu
  **ARMIA** palety (albo naciśnij `K` przy stawianiu lub na postawionym pociągu) i postaw lokomotywę i
  działo. Wybrana armia jest jedna dla wszystkiego, co stawiasz - obu palet oraz fabryki, punktu
  naprawczego, fortu i kopalni z paska - i zostaje, gdy bierzesz inne narzędzie; **JAK W MISJACH** daje
  każdemu obiektowi armię, jaką ma w misjach (pojazdom przeważnie naszą; wagon postawiony przy końcu pociągu - armię pociągu). Pociąg bez **lokomotywy** nie pojedzie. Na zaznaczonym wagonie:
  - **Jeden klawisz łączy i rozłącza: `C`** *(wersja testowa; w v0.2.14 `U` / `Shift+U` odczepiają
    przed / za wagonem, a `C` doczepia go do pociągu na torze)*. Zaznacz wagon i wskaż kursorem jeden z jego końców; mały kwadrat
    w tym miejscu pokazuje, co zrobi `C`, a wiersz pod wierszem stanu mówi to słowami.
    - *Jak rozłączyć skład*: wskaż koniec, którym wagon jest połączony z sąsiadem (pomarańczowy kwadrat), i
      naciśnij `C`. Skład rozłącza się w tym miejscu, nic się nie przesuwa.
    - *Jak doczepić wagon albo pociąg*: wskaż jego wolny koniec (zielony kwadrat) i naciśnij `C`. Pociąg, który stoi
      tuż przy tym końcu na tym samym torze (przerwa najwyżej 36 px, jak przy stawianiu wagonu; nie na torze
      obok), doczepia się tam, przerwa się zamyka, a armię dostaje od pociągu zaznaczonego. Pociągu stojącego
      dalej C nie rusza: najpierw przeciągnij go do końca.
    - Zaznacz kilka wagonów ramką: `C` wyjmuje je z pociągu jako osobny pociąg, a gdy należą do dwóch
      pociągów, łączy te dwa.
    - Wagon postawiony przy końcu pociągu doczepia się od razu (wyżej), tak samo pociąg przeciągnięty albo
      wklejony (`Ctrl+V`) tak, że dotyka pociągu swojej armii. Gdy dotyka pociągu innej armii, stoi osobno i
      wiersz stanu to mówi; `C` go doczepi.
    - Zaznaczony pociąg ma małe zielone kwadraty tam, gdzie wagony są połączone, i pomarańczowy tam, gdzie tylko
      dotyka innego pociągu. Panel wagonu (prawy klik) ma to samo w wierszu **LACZENIE (C)** oraz
      **WYJMIJ GO** dla wagonu w środku. Rozkazy pociągu zostają przy części z lokomotywą,
  - `R` zawraca pociąg, a `E` obraca jeden wagon w miejscu (lokomotywa tyłem w środku, działo na końcu),
  - przeciąganie kładzie pociąg na torze pod kursorem. Gdy się tam nie mieści (za krótki ślepy tor,
    inny pociąg), zostaje, a wiersz stanu mówi dlaczego.

  Mała piracka **Lokomotywa** (VID 5) to dla gry znacznik miejsca, gdzie na mapie z falami posiłków
  przybywają posiłki. Gra zabiera ją na starcie mapy (tylko jedną, gdy jest ich więcej - zaznacz ją, a
  wiersz stanu powie którą). Wiersz stanu przypomina o tym, gdy ją stawiasz albo dajesz jej armię
  piratów. Na mapie z edytora bez fal zostaje zwykłym pociągiem, jeśli stoi na mapie (za krawędzią,
  gdzie misje trzymają swoje, i tak znika); w innej armii też zostaje. Misja kampanii otwarta bez zmian
  nadal ją traci, a PRZESTAW NA PRZYJAZDY zabiera ją jako znacznik autorów.

  ![Rząd Pojazdów nad paskiem](img/vehicles-strip-pl.jpg)

- **Patrol.** W panelu pociągu (prawy przycisk) wybierz ROZKAZY: **PATROL...** i kliknij drugi koniec
  trasy na torze. Pociąg będzie jeździł tam i z powrotem między miejscem, gdzie stoi, a tym punktem.
  Wskaż punkt na mapie: za wjazd pociąg nie pojedzie, bo jego linii nikt nie przejedzie pod prąd
  (wiersz stanu to powie).
- **Więcej pociągów wroga**: kolejne pociągi z rozkazami, przyjazdy wroga (krok 5) i plan jego
  fabryki (krok 6). Do planu wróg potrzebuje fabryki: postaw ją (klawisz 5) na osobnym ślepym końcu i
  naciśnij `K`, żeby była wroga.
- **Skrzynka z pieniedzmi** (listwa) leży na torze. Jednostka gracza, która ją zbierze, dostaje 100.

**Panel pociągu** otwierasz prawym przyciskiem na dowolnym jego wagonie. Poza armią, obrotem,
odczepianiem i usuwaniem na mapie z przyjazdami ma on te wiersze (mapa ze starszej wersji ma tylko
**PATROL**, dopóki w panelu Przyjazdy nie wybierzesz **PRZESTAW NA PRZYJAZDY**):

- **ROZKAZY: JEDZ DO...** punktu albo **PATROL...** między miejscem, gdzie pociąg stoi, a punktem oraz
  **WALKA: ATAK**, **PILNUJ...** punktu albo **OBSZAR...** - dla pociągu każdej armii; punkt to
  kliknięcie na torze. ATAK, PILNUJ i PATROL wroga robi jego AI (z wagonem z działem; z samej
  lokomotywy AI robi taran). U innych armii ATAK poluje na najbliższy wrogi pociąg, jeden po drugim, a
  PILNUJ jedzie na punkt i go trzyma (bierze wrogi pociąg w promieniu 150 px).
- **OBSZAR...** działa inaczej: pociąg stoi tam, gdzie stoi, i broni strefy wokół klikniętego punktu
  (gdziekolwiek na mapie, także z dala od pociągu). Gdy wrogi pociąg wjedzie do strefy albo zbliży się
  do niej na 120 px, pociąg rusza i atakuje najbliższego. Wiersz **OBSZAR** ustawia promień (- 300 PX +)
  i to, co potem: **WRACA** na miejsce, gdy cel zginie albo odjedzie 240 px za strefę, albo **SCIGA**
  cel, aż zginie, i dopiero wraca. Zaznaczony pociąg pokazuje strefę jako okrąg i kropkowaną linię do
  jej środka. Kto jest wrogi, mówią zasady mapy: neutralni nie zaczynają walki.
- **PRZY WROGU** *(wersja testowa)*, dla pociągu na **PATROLU**: co robi, gdy w pobliżu pojawi się wrogi pociąg. **TRZYMA SIE
  TRASY** - jedzie dalej, a jego działa strzelają w przejeździe, jak patrole zawsze. **WRACA** - zjeżdża
  z trasy do wrogiego pociągu w zasięgu (- 300 PX +) i wraca, gdy cel zginie albo odjedzie 240 px dalej
  od miejsca, z którego zjechał. **SCIGA** - jedzie za celem, aż zginie. Potem dojeżdża do bliższego końca
  trasy i znowu patroluje. Patrol wroga to patrol jego AI: jego **WRACA** rusza za wrogim pociągiem blisko
  końców trasy i wraca, jak dotąd; dwa pozostałe wybory działają jak u innych.
- Pociąg, który przejmie inna strona (w grze: jego lokomotywa zniszczona, a twoja lokomotywa sprzęga
  się z jego wagonami), traci rozkaz na dobre. Potem robi już tylko to, co każe mu nowa strona.
- **CEL: WSKAZ...** i kliknięcie jednostki albo budynku innej armii (przy fortyfikacji jednego z jej
  dział): pociąg atakuje go po starcie poziomu zamiast innego rozkazu, a potem pociąg wroga przechodzi
  pod swoje AI, a pozostałe stają. **START: OD RAZU** albo **PO n S** wstrzymuje rozkaz do tego
  czasu. `-` i `+` zmieniają czas o 10 s, a z `Shift` o 1 s; tak samo działają wszystkie czasy w panelu
  Przyjazdy i w planie fabryki.
- **ODBUDOWA: NIE / RAZ / 3 RAZY / ZAWSZE** i **ODBUDOWA ZA** (sekundy po stracie) - dla pociągu wroga,
  neutralnych albo piratów z rozkazem. Gdy jego lokomotywa zostanie zniszczona albo przejęta, AI wroga
  (w pierwszej wolnej fabryce) albo najbliższa fabryka jego armii buduje ten sam pociąg z tym samym
  rozkazem; pociąg z rozkazem OBSZAR, ATAK albo PILNUJ najpierw wraca tam, gdzie stał stracony. Nie
  dla twoich pociągów. Pociąg piratów musi mieć do tego Mocną lokomotywę (VID 10), bo małą piracką
  Lokomotywę (VID 5) skrypty zabierają na starcie jako znacznik posiłków.
- **NA CZERWONYM: STAJE** (jak każdy pociąg) albo **JEDZIE**: każdy pociąg tej armii jedzie wtedy pod
  prąd linią jednokierunkową, na której twoje pociągi i pociągi wroga stają, a wyjazd z poziomu
  wypuszcza go też poza mapę, na ukryty tor. Tylko linią fabryki pod jej bramę nie wjedzie. To jedna
  zasada dla całej armii.
- **AKTYWNOSC: AKTYWNY** albo **BIERNY**, a do tego **USTAWIA**, **ZYCIE** i **AMUNICJA** *(wersja
  testowa; w v0.2.14 każda uzbrojona jednostka ma STRZELA: SAMO / NA ROZKAZ)* - opis niżej.
  Fort, wieża i inne uzbrojone budynki mają zamiast tego **STRZELA: SAMO** albo **NA ROZKAZ** (neutralne
  **W ODPOWIEDZI** albo **NIGDY**): gra nie ma dla nich przełącznika aktywności.

**Aktywność, życie i amunicja pociągu** *(wersja testowa)*. Armia i aktywność to dwie różne rzeczy:
- `K` zmienia armię: zaznaczonego pociągu albo obiektu, a przy stawianiu - tego, co postawisz. Gdy ramką
  zaznaczysz kilka rzeczy, `K` zmienia je wszystkie naraz.
- `A` przełącza **aktywność** zaznaczonego wagonu, `Ctrl+A` całego jego składu - tak samo jak te klawisze
  w grze. Działa aktywnego wagonu same strzelają do wroga w zasięgu, a biernego tylko do tego, co mają
  rozkaz atakować. W edytorze każdy wagon każdej armii ma paski życia i amunicji, a obok nich kropkę
  aktywności: jasna to aktywny, ciemna - bierny.
- W panelu pociągu: **USTAWIA: CALY SKLAD** albo **TEN WAGON** mówi, co zmieniają wiersze pod nim.
  **AKTYWNOSC: AKTYWNY / BIERNY**. **ZYCIE: - 100 % +** co 10 %. **AMUNICJA: - 20 Z 20 +**, po jednym
  pocisku; wagon bez działa nie ma wiersza AMUNICJA. Życie i pociski zapisują się z mapą i wagon ma je
  po starcie poziomu, na każdym poziomie trudności: trudność zmienia pełną wartość, a wagon zachowuje
  swój udział. Ctrl+Z cofa każdą zmianę.

![Aktywność, życie i amunicja pociągu](img/train-state-pl.jpg)

![Panel pociągu](img/train-panel-pl.jpg)

![Pociąg pilnujący obszaru](img/area-watch-pl.jpg)

Pociąg stojący na linii, która pcha (wyjazd z fabryki, tor punktu naprawczego, linia semafora), na
starcie poziomu dojeżdża do końca tej linii i dopiero tam zaczyna rozkaz. Gdy punkt leży za linią
jednokierunkową, na którą pociąg nie może wjechać, edytor mówi to przy wydaniu rozkazu i w opisie
wiersza ROZKAZY. W grze taki pociąg dojeżdża do linii i staje.

**Armie.** Na mapie z edytora neutralni (armia 2) nigdy nie strzelają pierwsi. Gdy ktoś trafi neutralne
działo, fortyfikację albo uzbrojony wagon, ono i uzbrojeni neutralni, którzy to widzą, odpowiadają ogniem
tylko tej stronie, do końca misji. Ta strona może wtedy strzelać do nich. *(wersja testowa)* Neutralny
bez działa - wagon ze skrzyniami, lokomotywa, budynek - nie może odpowiedzieć i zostaje w spokoju: pocisk,
który w niego trafi, nie robi z niego celu, więc wagony neutralnych mogą stać jako dekoracja obok walki.
(Wybuch tuż obok nadal je rani, a pociąg, któremu każesz taki wagon zaatakować, zaatakuje go.) Piraci (armia 3) walczą ze wszystkimi,
a wszyscy z nimi. Panel jednostki neutralnych albo piratów zmienia to dla całej jej armii: **W WALCE:
ODPOWIADA NAPASTNIKOM** (zwyczaj neutralnych) albo **WSZYSCY** (zwyczaj piratów). Dla ciebie piraci są
wrogiem w obu przypadkach: na minimapie są ciemnofioletowi (w v0.2.14: ciemnoszarzy), nad nimi masz kursor ataku, a prawy klik z
zaznaczonym pociągiem ich atakuje. Misje kampanii mają dawne zasady gry.

Neutralną fabrykę przejmujesz jak w misjach kampanii: gdy twój pociąg dojedzie do jej świateł na końcu
linii wyjazdowej, gdzie zatrzymują się wjeżdżające pociągi. Wystarczy około 90 px od nich (albo około
100 px od budynku), więc przejmuje ją też pociąg przejeżdżający tak blisko jak w misjach. Neutralny
punkt naprawczy przejmujesz, gdy twój pociąg wjedzie na jego linię albo podjedzie do niego. Przejmują je
tylko twoje pociągi i potem zostają już twoje. Mapa zrobiona przed tą wersją przejmuje je tak dopiero po
ponownym zapisaniu w edytorze. Fortyfikację albo kopalnię przejmujesz, gdy nie mają już dział.

Pamiętaj o zasadzie gry: fabryka, punkt naprawczy i fortyfikacja stoją **na torze albo tuż przy nim**.

### 8. Ozdoby

**Dekoracje** to trawa, krzaki, kwiaty, kamienie, bruk, podsypki, wraki... We Wszystkich obiektach każda jest w temacie swojego terenu, a wszystkie
razem są na jednej liście, **DEKORACJE**. `[` `]` w dowolnym narzędziu kładą ją na rząd nad paskiem.

Rząd pokazuje temat (strzałki zmieniają strony), nad dekoracją pod wskaźnikiem widać jej nazwę, a
kliknięcie wybiera ją, tak jak `[` `]`. Kliknięcie na mapie stawia jedną dekorację tak, jak ją widać
(`R` `E` ją obracają). Przeciąganie rozrzuca je w promieniu (Ctrl+kółko, `+` `-`) w losowych wyglądach,
nigdy bliżej niż ustawiony odstęp (`<` `>`). Shift+przeciąganie je zbiera.

Dekoracja wybrana we **Wszystkich obiektach** stawia się tak samo. Gdy stamtąd stawiasz drzewo, dom
czy co innego, rząd nad paskiem też pokazuje jego temat.

Podsypka postawiona w ten sposób to łata żwiru do ozdabiania, gdziekolwiek: leży tak głęboko jak pod
szyną, więc wygląda jak podsypka toru, a obracasz, podnosisz, kopiujesz i usuwasz ją jak każdą
dekorację. Postawiona dokładnie tam, gdzie leży szyna, staje się podsypką tej szyny (i odtąd idzie
razem z nią). Podsypkę pod samym torem zmieniasz w MALUJ PODSYPKE narzędzia Tory („Podsypka” wyżej).

**Pomoce przy stawianiu** są w rzędzie nad paskiem, gdy coś stawiasz (strona pomocy 30); na początku
wyłączone.
- **SIATKA** (`Ctrl+G`) stawia na punktach siatki o wybranym rozmiarze to, co stawiasz, i to, co
  przeciągasz w Zaznacz - części mostów, latarnie i płoty w rzędzie.
- **NA TOR** (`N`) kładzie obiekt blisko szyny na jej linii, obrócony wzdłuż toru (`R` `E`: na drugą
  stronę), a most łukowy pod szynami, na ich wysokości, jak w misjach.
- **WYSOKOSC** (`PgUp` / `PgDn` albo Shift+kółko, `Home`) ustawia wysokość przed postawieniem, także
  pędzla Kalkomanie; podgląd ją pokazuje.
- **OBROT: LOSOWY** (`Q`) obraca każdy obiekt inaczej; podgląd pokazuje następny obrót, `R` `E`
  losują inny.
- **STAWIAJ: POJEDYNCZO / ROZRZUC** (`X`) - osobno dla każdego obiektu i zapamiętane na następny raz.
  Trawa, krzaki i podobne rozrzucają się przy przeciąganiu, reszta idzie pojedynczo (dekoracja wraku
  już się nie rozrzuca). Drzewo albo kwiat też możesz rozrzucać.
- **LOSOWA WYSOKOSC** stawia każdy obiekt, pojedynczo czy rozrzucany, trochę wyżej albo niżej niż WYSOKOSC, losowo,
  najwyżej o liczbę obok (`-` `+`). Podgląd pokazuje wysokość następnego.
- **Skrzynka z pieniędzmi** staje na najbliższym punkcie toru do 30 px od niej, stopień nad szynami; dalej
  zostaje na ziemi. Z jej **NA TOR: WYL.** (`N`, także przy zaznaczonej skrzynce, albo wiersz w jej panelu)
  zostaje tam, gdzie ją kładziesz, na ziemi obok toru, jak niektóre skrzynki w misjach.

**Kopiuj i wstaw.** `Ctrl+C` kopiuje to, co zaznaczone (fortyfikację razem z działami), `Ctrl+V`
wstawia kopię pod wskaźnikiem, a `Ctrl+D` obok oryginału. Każde z nich to jedno cofnięcie. Pociąg sam
zabiera szyny, na których stoi: wklejony na tor staje na tym torze (tyle wagonów, ile się zmieści),
wklejony na pusty teren przynosi swoje szyny. Zaznaczone szyny też się kopiują, razem z podsypką,
stojącymi na nich pociągami i liniami jednokierunkowymi między nimi. Ramka nad samymi szynami bierze
szyny; żeby ramka brała szyny razem z obiektami, ustaw w wierszu narzędzia Zaznacz **RAMKA BIERZE: Z
SZYNAMI**. Skopiowana fabryka albo semafor bez swojego toru
nie ma własnej linii, dopóki nie przeciągniesz jej na tor.

**Odbicie lustrzane.** `Ctrl+M` odbija to, co zaznaczone, w miejscu, lewą stronę z prawą, a
`Ctrl+Shift+M` górę z dołem. To samo robią wiersz **LUSTRO** narzędzia Zaznacz i **ODBIJ ZAZNACZONE**
w Menu. Zaznaczony pociąg zabiera szyny, na których stoi. Zaznaczony tor układa się na nowo w lustrze i dalej się łączy - szyny, zwrotnice, podsypka,
most pod nimi, linie jednokierunkowe między jego punktami - a pociągi jadą razem z nim. Obiekty
obracają się w drugą stronę, a to, co ma tylko jeden obrazek, jest rysowane odwrócone - w edytorze i w
grze. Przy odbiciu góra-dół taki obiekt zostaje ze swoim obrazkiem: lustro pokazałoby jego tył, a tego
nie namalowano. Rozkazy, przyjazdy i plany, które wskazują na odbijany tor, idą razem z nim. Teren, woda
i to, co namalowane na ziemi, zostają, jak były. Gdy nic nie jest zaznaczone, odbija się kopia i `Ctrl+V` wstawi ją taką. Odbicie cofasz jednym
cofnięciem.

**Obracanie kawałka mapy.** Zaznacz kawałek z torem (ramką przy **RAMKA BIERZE: Z SZYNAMI**
albo pojedynczą szynę) albo kilka rzeczy i wciśnij `R`: obróci się w miejscu o ćwierć obrotu w prawo, a
`E` o ćwierć w lewo. Kolejne wciśnięcie obraca o następną ćwiartkę, cztery wracają do początku. Tor
układa się na nowo obrócony i dalej się łączy - szyny, zwrotnice, podsypka, mosty, linie
jednokierunkowe - a pociągi, rozkazy i rzeczy na nim jadą razem z nim, każda zwrócona w nową stronę.
Mapę widać pod kątem, więc obrócony kawałek w jedną stronę się wydłuża, a w drugą skraca: linia 4 szyn w
dół ekranu staje się linią 4 szyn w poprzek, dłuższą. Tor obraca się tylko o ćwiartki: szyna nie ma
kształtu pośrodku. Rzeczy z jednym obrazkiem (drzewo, skała) zostają z nim i tylko się przesuwają. Gdy
nic nie jest zaznaczone, `R` / `E` obracają kopię i `Ctrl+V` wstawi ją taką. Obrót cofasz jednym
cofnięciem.

**Cienie w terenie.** Postawione obiekty rzucają własne cienie, jak w grze. Tam, gdzie gęsto stoją
rośliny albo kamienie, te cienie nakładają się na siebie w ciemne plamy; jeśli chcesz, zaznacz je
(ramka bierze wiele) i kliknij **CIENIE: W TEREN** w wierszu narzędzia Zaznacz: ich cienie zostaną
wpisane w teren, jeden równy cień tam, gdzie zachodzą na siebie, a same obiekty własnych już nie
rzucają. **NA ZYWO** oddaje im własne cienie. Gdy nic nie zaznaczysz, oba przyciski działają na całą
mapę (W TEREN bierze rośliny, kamienie i inne nieruchome ozdoby); edytor najpierw pyta, podając liczbę
obiektów, a całość to jeden krok cofania. Jednostki, budynki, pociągi i wszystko, co się rusza, ma
animację albo da się zniszczyć, zostają z własnymi cieniami. Malowanie terenu zostawia cień, podniesiony
albo obniżony teren dostaje go na nowo, a obiekt, który przesuniesz albo usuniesz, zabiera swój cień ze
sobą. Wpisany cień leży tylko na ziemi, nie na innych obiektach: krzak obok takiego drzewa nie jest już
przez nie przyciemniony, a gdy skrypt mapy usunie taki obiekt, jego cień zostanie. Gra bez OpenLocoland
rysuje oba cienie, więc ziemia jest tam ciemniejsza.

**Zestawy z misji** (Wszystkie obiekty). To, co autorzy zawsze stawiali razem, jest tu jednym obiektem,
a jego panel wybiera część: słup graniczny ze świdrem (cały albo złamany), wyjście z poziomu z jego
szczytem, maszt albo dworzec z flagą, kominy z dymem albo poświatą, szyb naftowy, basen.
- **Zgniatacz** (PIRACI) stoi w poprzek toru i co 25 sekund gryzie wszystko poza swoją armią. Jego
  panel mówi, kiedy staje: gdy padną wieże jego armii albo nigdy.
- **Scylla** (BAGNO) na ukośnym torze gryzie każdego co 15 sekund.
- Gdy padną wieże piratów, świdry się łamią.

Cytadela, Charybda, gniazdo much, zgniatacz i Scylla działają na każdej mapie, także w misji z kampanii
otwartej w edytorze i na mapie z twoim własnym skryptem. Cytadela albo zgniatacz dodane do misji 4 lub 18
działają obok tych z misji. Tylko w misji 6, której skrypt sam prowadzi swoją Charybdę, gniazda i Scylle,
te, które postawisz, słuchają tego skryptu, a edytor mówi ci o tym przy zapisie.

**Region** (listwa): przeciągnij jego prostokąt. Jego panel ustawia mgłę (mgła, pył, opar, poświata) i
rozpryski, nad nim albo nad całą mapą. Stworzenie postawione w środku regionu trzyma się go.

W narzędziach Zaznacz, Usun i Region widać przerywaną ramkę każdego regionu z małym **uchwytem**
pośrodku. Kliknięcie uchwytu zaznacza region, nawet gdy stoją w nim inne obiekty, przeciągnięcie go
przesuwa, a prawy przycisk otwiera panel (także w Zaznacz). Kliknięcie w regionie tam, gdzie nic nie
stoi, też go zaznacza; narzędzie Usun i `Del` go usuwają.

Efekty, które w edytorze nie mają obrazka (bąbelki, kręgi na wodzie, dym, iskry, ogień), mają w swoim
miejscu mały błękitny znacznik, widoczny tylko w edytorze. Dzięki niemu efekt zaznaczysz i usuniesz.

Mgła (wiersz **NAD** jest osobno) jest najgęstsza nisko, a obiekty z niej wystają. Nad regionem
przybiera kształt zagłębienia, np. dna jeziora; na płaskim terenie to zabarwiony prostokąt. **NAD:
CALA MAPA** robi z niej mgiełkę nad całym widokiem, jak w misjach 7, 13 i 18, a wybuchy regionu
zamienia w pluski na całej mapie.

**WYSOKOSC**: **WYZEJ** i **NIZEJ** przesuwają poziom regionu razem z jego mgłą, o cztery poziomy na
kliknięcie (PgUp / PgDn albo Shift+kółko na zaznaczonym regionie robią to samo), a **NA ZIEMI** (Home)
stawia go z powrotem na poziomie ziemi pod nim. Przydaje się, gdy mgła leży za głęboko i jej nie widać
albo wisi za wysoko. Prostokąt zostaje na ekranie tam, gdzie był. Region rozprysku wody nie ma własnej
ramki: idzie ze swoją wodą (żeby ją podnieść albo opuścić, zaznacz wodę: zob. 3. Woda, bagno, lawa).

**WYGLAD MGLY** wybiera, jak mgłę widać:
- **ROZJASNIA** dodaje swój kolor - na ciemny grunt; na śniegu i piasku jej nie widać.
- **PRZYCIEMNIA** zabiera światło, jak mgły misji 1 i 7 - na jasny grunt. Widać wtedy odwrotność
  koloru mgły: różowy opar barwi śnieg na zielono.

**PYL** albo **OPAR** ustawiają PRZYCIEMNIA, jak w misjach 1 i 7, a **MGIELKA** albo **LUNA** -
ROZJASNIA; potem możesz to zmienić.

**RUCH MGLY** mówi, co mgła robi:
- **STOI**,
- **NARASTA NA STARCIE** - podnosi się raz od dołu po wczytaniu mapy (około pół sekundy na poziom
  wysokości) i zostaje; edytor pokaże narastanie, gdy to wybierzesz,
- **PULSUJE** - wzbiera i opada, dopóki mapa działa. **PULS: WOLNY, ZWYKLY, SZYBKI** to raz na 12, 6
  albo 3 sekundy czasu gry.

Temat **EFEKTY** we Wszystkich obiektach ma też region i region z kręgami w deszczu.

### 9. Zobacz, jak działa

Menu → **TEST BEZ ZAPISU** (albo `Ctrl+R`) uruchamia mapę w edytorze taką, jaka jest teraz, zapisaną
czy nie, tak jak w grze: pociągi jeżdżą, działa strzelają, przyjeżdżają pociągi z panelu Przyjazdy.
Nic nie pyta i nic się nie zapisuje, bo mapa działa z ukrytej kopii; wynik z testu nie trafia na listę
najlepszych.

`Ctrl+R` wraca do edytora, do mapy takiej, jak przed uruchomieniem; niezapisane zmiany są dalej
niezapisane, a `Ctrl+Z` cofa je jak przedtem. Tak samo wraca menu gry pod `Esc` (WROC DO EDYTORA na
stronie z odprawą albo WYJDZ Z GRY → WROC DO EDYTORA) i koniec poziomu, wygrana czy przegrana - od razu, także na
dużej mapie. WYJDZ Z GRY → TAK prowadzi do menu głównego, jak **POWROT DO MENU** (najpierw pyta o
niezapisane zmiany). *(wersja testowa; w v0.2.14 TAK też wraca do edytora, a na dużej mapie powrót
trwa minutę albo dwie.)*

### 10. Ustawienia misji i teksty

Menu → **USTAWIENIA MISJI** (albo zębatka na listwie) otwiera okno w ramie samej gry. Jego strony -
MISJA, ODPRAWA, GRACZ, WROG, SWIAT, WODA, MUZYKA i SKRYPT - są wypisane po lewej. Kliknij stronę (albo
użyj strzałek w górę i w dół), żeby ją zobaczyć.

- Wybór się klika; ustawiony jest podświetlony i podkreślony.
- Liczba ma `[-]` i `[+]`. Z Shiftem krok jest większy, a przytrzymane liczą dalej.
- Linię tekstu (tytuł, nagłówek, ostrzeżenie przed wodą) klikasz i piszesz; `Enter` ją zatwierdza.

Nie ma przycisku OK. Każda zmiana to jeden krok do cofnięcia (`Ctrl+Z` albo okrągły przycisk cofania po
lewej stronie okna), a **WROC DO MAPY** zamyka okno. Wartość, której nie da się użyć, zostaje
odrzucona, a okno mówi dlaczego nad tytułem strony.

Żeby znaleźć ustawienie, wpisz jego słowo, po polsku albo po angielsku, z polskimi literami albo bez.
Okno wypisze ustawienia, które je mają, razem z ich stronami. `Enter` albo kliknięcie przenosi na
stronę z tym ustawieniem podświetlonym, a `Esc` czyści szukanie.

Ustawienia:

- **Tytuł** na stronie własnych map i **nagłówek odprawy** to zawsze nazwa mapy wielkimi literami.
  Widać je tutaj, ale nie zmienisz ich tutaj. Żeby je zmienić, daj mapie inną nazwę (**ZMIEN NAZWE /
  USUN** w Menu albo zapis pod inną nazwą).
- **Pieniądze na początku** - nowa mapa zaczyna z 0. Daj graczowi trochę (np. 1000), inaczej fabryka
  niczego nie zbuduje.
- **Pora dnia na początku** - dzień, wieczór, noc albo ranek; potem pory zmieniają się co 5 minut.
  *(wersja testowa)* Edytor pokazuje mapę w tym świetle; cztery przyciski nad muzyką w prawym górnym
  rogu ustawiają to samo.
- **Pogoda** - deszcz, śnieg, chmury, chmury burzowe albo meteoryty - i **jak często**: nigdy, od czasu
  do czasu (przychodzi i odchodzi, mniej więcej co pół minuty) albo cały czas.
- **Błyskawice** - błyska przy czystym niebie, a z deszczem tylko wtedy, gdy pada. Przy śniegu,
  chmurach i meteorytach ich nie ma.
- **Latające nad mapą** - nic albo muchosmoki, ptaki lub zimowe szerszenie z misji, i ile ich ma być.
  Gdy jest ich mniej, następny przylatuje zza krawędzi mapy, jak w misjach. Kliknięcie, które go
  rozgniata, daje graczowi 1 pieniądz. Możesz je też postawić ręcznie (są wśród jednostek w palecie).
- **Dynie** i **najwyżej** - dynie z misji 4, 10 i 11 (Dynia, w palecie wśród jednostek i istot;
  wyszukiwanie znajduje ją po nazwie). Każda zaczyna jako malutki blady pąk - tak pokazuje ją edytor - i
  rośnie; po pół minuty wzlatuje i pęka. Na nowej mapie są wyłączone: przy NIE pękają raz, bez nasion,
  i znikają. TAK sprawia, że rozsiewają się jak w misjach - z nasion tam, gdzie spadną, rosną nowe -
  aż do granicy, na początek 20, jak w grze; nasion ubywa dużo wcześniej, więc przy 20 bywa naraz około
  dziesięciu dyń. Postaw kilka sam, żeby wybrać, gdzie zaczną; gdy żadnej nie postawisz, przy TAK kilka
  zacznie w przypadkowych miejscach na suchym lądzie. Trafiona dynia też pęka.
- **Strona gracza** - zielona, jak w grze, albo kolor innej strony: czerwona (wroga), żółta
  (neutralnych) lub czarna (piratów). Jednostki, flagi, pasek stanu i lista fabryki gracza biorą ten
  kolor, a tamta strona dostaje zieleń; pozostałe zostają w swoich kolorach (minimapa i poświata
  zaznaczonego pociągu też, a twoja jednostka pod kursorem świeci jaśniejszym odcieniem koloru
  gracza). Zmieniają się tylko kolory, jednostki gracza są dalej jego. Przy żółtej stronie pasek i
  lista są jaskrawożółte, żeby odróżniały się od nich ciemniejsze żółte pola kolejki fabryki. Przy
  czarnej są ciemnofioletowe, a zaznaczony pociąg świeci szaro, żeby było je widać. Kropki ścieżki to
  rozkazy, więc mają swoje kolory (jazda zielone, atak czerwone).
- **Muzyka, grana po kolei** - lista plików z folderu `music` gry. Plik przesuwasz `[^]` i `[V]`,
  a usuwasz `[X]`. **+ DODAJ...** wypisuje pliki z folderu; kliknięcie dodaje plik za wybranym na
  liście (klik na liście wybiera) albo na końcu. Poziom gra je po kolei, w kółko; jeden plik gra bez
  końca, a pusta lista to cisza. `mus00` to muzyka zwycięstwa.
- **Atakujących naraz** - ile pociągów wroga atakuje jednocześnie.
- **Przyjazdy pociągów** - ich liczba i przycisk do ich panelu (krok 5). Mapa ze starszej wersji ma tu
  **fale posiłków gracza** i **ich pociąg** (numery, np. `5,20`), dopóki jej nie przestawisz.
- **Pociągi na początku** - pociągi wroga na mapie od startu misji. **+ NOWY** i kliknięcie na torze
  stawia lekki pociąg z działami autorów (**SZABLON...** daje mu inny z ich pociągów). Pociąg **WALCZY**
  ze swojego punktu albo **PATROLUJE** (kliknij wtedy na torze drugi koniec patrolu). **WSKAZ** wskazuje
  punkt od nowa, **X** usuwa pociąg. Na czas wskazywania okno znika; prawy przycisk albo `Esc` przywraca
  je bez punktu.
- **Plan fabryki wroga** - ile ma pociągów. **Plan...** otwiera panel fabryki wroga, w którym je
  ustawiasz.
- **Przypływ wody, jak w misji 15** - woda mapy (albo bagno, albo lawa) rośnie od podanego **poziomu**
  do wyższego. Zaczyna **po** tylu sekundach i rośnie **przez** tyle, a potem zostaje. Z **Potem opada i
  wraca** opada równie wolno i wraca, jak w misji 15. **Z deszczem** sprowadza deszcz od 10 s przed
  przypływem do jego szczytu, a tekst **ostrzeżenia** przychodzi jako wiadomość 10 s wcześniej.

  Jednostki i pociągi pod wodą toną jak w misji. Pociągi wroga uciekają na tor, do którego woda nie
  dochodzi, i nie wjeżdżają na tory pod wodą (twoje mogą). Zamknięcie okna kładzie taflę cieczy na
  całej mapie, na poziomie początkowym, żeby mogła rosnąć wszędzie. W edytorze **F** pokazuje, co zaleje
  poziom końcowy: teren na niebiesko, czerwone znaki na szynach i jednostkach pod wodą i zielony tam,
  dokąd pojadą pociągi wroga.
- **Jak kończy się misja** *(wersja testowa: ten punkt i pięć następnych; w v0.2.14 strona nazywa się
  TRANSPORT i ma jeden dodatkowy sposób wygranej - wagon do dowiezienia w miejsce na torze, PRZEGRANA
  Z NIM TAK / NIE)* (strona WARUNKI ZWYCIESTWA, na liście po lewej WARUNKI). Dwie listy:
  **WYGRANA, GDY** i **PRZEGRANA, GDY**, każda z **DOWOLNY** (pierwszy spełniony warunek kończy misję -
  dawny sposób gry i ustawienie na start) albo **WSZYSTKIE** (każdy; warunek liczy się, odkąd raz był
  spełniony, nawet jeśli już nie jest). Kliknięcie warunku pokazuje pod listami jego ustawienia, z
  **USUN**; **+ DODAJ** pod listą wstawia rodzaj, którego na niej jeszcze nie ma. **POKONAJ WROGA**
  (wróg miał jednostki i już ich nie ma, a jego pociągi nie mają już przyjechać) i **STRAC WSZYSTKO**
  (żadnej jednostki, fabryki ani pociągu w drodze) to zasady samej gry. Wróg do pokonania to każda
  armia, która jest twoim wrogiem - czerwona i taka, która sama do ciebie strzela, jak piraci: liczą
  się jej lokomotywy, wagony i działa, jej fabryka, póki stoi i działa, i jej pociągi, które mają
  jeszcze przyjechać; punkt naprawczy i inne budynki, roboty, stworzenia, miny i fabryka w ruinie nie.
  Mapa zrobiona wcześniej dostaje tę zasadę, gdy zapiszesz ją znowu w edytorze. Każda mapa zaczyna z
  obiema, z DOWOLNY. Bez POKONAJ WROGA zniszczenie
  wroga nie daje wygranej - dają ją tylko twoje pozostałe warunki; bez żadnego warunku misja sama się
  nie kończy. Wygrana i przegrana w tej samej chwili to przegrana. **CELE NA EKRANIE** - **NA
  STARCIE** (jak dotąd: tekst zadań na początku i pod klawiszem O), **ZAWSZE** (do tego linia
  każdego warunku w prawym górnym rogu ekranu, biała, póki otwarty, zielona po spełnieniu, czerwona
  po przegranej - **LINIA CELU** w ustawieniach warunku to ta linia: kliknij ją i wpisz własną albo
  zostaw tę rodzaju) albo **NIE** (gracz nie dostaje żadnych celów, na zagadkę). Linie celów wymagają
  tej wersji gry: w starszej mapa działa tak samo, tylko bez nich.

  ![Strona WARUNKI w Ustawieniach misji z wybranym POKONAJ WROGA](img/mission-goals-pl.jpg)

- **Przetrwaj** (WARUNKI, **PRZETRWAJ** w WYGRANA, GDY) - wygrana, gdy misja trwa już tyle minut
  czasu gry, bez względu na to, co zostało na mapie: zegar stoi, gdy gra jest zatrzymana, i biegnie
  szybciej przy wyższej prędkości gry. **MINUTY** - **-** i **+** zmieniają o minutę, z Shiftem
  o dziesięć (po dodaniu 10, najwyżej 240). Przy DOWOLNY wystarczy wytrzymać - STRAC WSZYSTKO może
  jeszcze wcześniej zakończyć misję; przy WSZYSTKIE trzeba też spełnić pozostałe warunki wygranej,
  przed upływem czasu albo po nim.
- **Zniszcz wszystkie** (WARUNKI, **ZNISZCZ WSZYSTKIE** w WYGRANA, GDY) - wygrana, gdy wrogowi
  (czerwonym) nie został żaden obiekt jednego rodzaju, zniszczony albo przejęty. **RODZAJ** - **<**
  **>** przechodzą przez budynki (fabryka, punkt naprawczy, fort, kopalnia), potem wagony pociągów
  i wagony z modów. Rodzaj, którego wróg nie ma już na starcie, jest spełniony od razu. W WYGRANA,
  GDY mieszczą się najwyżej cztery warunki.
- **Zniszcz cele** i **cele stracone** (WARUNKI, **ZNISZCZ CELE** w WYGRANA, GDY, **CELE STRACONE** w
  PRZEGRANA, GDY) - obiekty oznaczone na mapie: wygrana, gdy zginie ich tyle, ile trzeba, z tych do
  zniszczenia, przegrana - gdy tyle zginie z tych do obrony. Zaznacz obiekty na mapie (klik,
  Ctrl+klik, ramka), otwórz warunek i naciśnij **WEZ**: bierze tylko to, co gra potrafi zniszczyć -
  wagony, budynki, działa, najwyżej 16 - a wiersz stanu mówi, ile wzięto i ile pominięto. W
  edytorze i w grze cel ma mały znak przy pasku życia: czerwony celownik do zniszczenia (w grze razem z
  paskami - klawisz I albo pod kursorem), niebieską tarczę do obrony (zawsze). **DALEJ**
  pokazuje je po kolei na mapie, **ODRZUC** zdejmuje z listy zaznaczone, **WYCZYSC** wszystkie.
  **ILE** - **DOWOLNY** (wystarczy jeden), **WSZYSTKIE** albo liczba strzałkami **<** **>**. Cel
  przejęty przez gracza liczy się jak zniszczony, przejęty przez wroga - jak stracony. Znacznik idzie
  za obiektem przy przesuwaniu, kopia obiektu nie jest celem, a Ctrl+Z przywraca usunięty cel razem
  ze znacznikiem. Przy CELE NA EKRANIE: ZAWSZE linia liczy cele: 1 / 3.
- **Przejmij budynki** (WARUNKI, **PRZEJMIJ BUDYNKI** w WYGRANA, GDY) - wygrana, gdy gracz ma o tyle
  więcej fabryk, punktów naprawczych, fortów i kopalni niż na starcie - odebranych wrogowi albo
  niczyich. Budynek, który gracz straci, odejmuje jeden. **ILE** - **WSZYSTKIE** (nie został żaden
  taki budynek, który nie jest gracza; zniszczony nie przeszkadza) albo liczba strzałkami **<** **>**,
  najwyżej tyle, ile budynków na mapie nie jest gracza. Na mapie, na której gracz ma już wszystkie,
  warunek nigdy się nie spełni.
- **Przywieź wagon** (WARUNKI, **PRZYWIEZ WAGON** w WYGRANA, GDY) - dowieźć wagon wybranego
  rodzaju na jego miejsce. **WAGON** - **<** **>** przechodzą przez rodzaje, najpierw wagony z
  modów; wystarczy dowolny taki wagon gracza. **MIEJSCE** - **WSKAŻ**, potem klik na torze, gdzie
  wagon ma dojechać (dodany bez miejsca od razu o nie prosi). **W PROMIENIU** - jak blisko miejsca musi
  podjechać. **WAGON STRACONY** w PRZEGRANA, GDY: misja przegrana, gdy ostatni taki wagon zostanie
  zniszczony albo zabrany przez wroga. **CEL** - **PUNKT** (miejsce na torze) albo **WYJAZD**: wagon ma opuścić
  mapę jednym z jej wjazdów - **WSKAZ** pokazuje linie mapy wychodzące za krawędź, kliknij tę
  właściwą. Pociąg gracza z takim wagonem w składzie może wtedy tą linią wyjechać (każdy inny pociąg
  nadal staje przy jej światłach), a pociąg z takim wagonem, który stanie przy światłach, sam jedzie dalej
  (ale nie taki, który dopiero tym wjazdem przyjechał); misja jest
  wygrana, gdy wagon minie światła albo gdy jego pociąg stanie na końcu toru za krawędzią (długi
  pociąg z wagonem na końcu). **POKAZ MIEJSCE** - TAK: gra rysuje na ziemi kółko wokół
  miejsca - dla punktu tak duże jak **W PROMIENIU**, dla wyjazdu wokół świateł - i migający punkt na
  minimapie; pociągi przejeżdżają po kółku. Nowa reguła startuje z TAK (NIE na zagadkę; mapa
  zapisana z NIE tak zostaje). Edytor pokazuje kółko i punkt zawsze, tak jak są teraz ustawione. **GDY ZNISZCZONY** - **PRZEPADA** (jak
  dotąd, domyślnie) albo **LEZY**: zniszczony wagon zostawia na torze swój ładunek, złotą zębatkę.
  Pociąg dowolnej strony z wagonem naprawczym, który postoi przy ładunku 2 sekundy, zabiera go za
  jedną minę - wagon naprawczy dymi przy tym jak przy stawianiu miny, a pociąg, który ruszy, zaczyna
  od nowa - i do tego pociągu dochodzi nowy wagon tego samego rodzaju z ładunkiem, w jego armii.
  Wagon naprawczy bez miny go nie zabierze (gracz dostaje o tym komunikat). Przy LEZY przegrana
  nazywa się **LADUNEK ZABRANY**: przegrana, gdy ładunek zabierze inna strona, a zasada ucieczki
  przechodzi na nowy wagon. POKONAJ WROGA nadal też wygrywa, póki jest w WYGRANA, GDY (przy
  WSZYSTKIE potrzebne jest jedno i drugie). Zadania
  piszesz własnymi słowami - napisz, dokąd jechać, np. "Ucieknij z zębatką, zanim dopadnie cię
  pogoń!".

  Jak zrobić mapę, którą wygrywa się ucieczką z wagonem, krok po kroku:
  1. Daj mapie drogę na zewnątrz: tor, który biegnie dalej za krawędź, a na nim **Linia
     jednokierunkowa** (albo wjazd przyjazdu i jego **POSTAW SWIATLA**).
  2. W Ustawieniach misji, na stronie WARUNKI, kliknij **+ DODAJ** pod WYGRANA, GDY i wybierz
     **PRZYWIEZ WAGON**; **WAGON** wybierz strzałkami **<** **>** (może być wagon z moda, na przykład
     zębatka).
  3. Ustaw **CEL** na **WYJAZD**, kliknij **WSKAZ** i kliknij linię, którą wagon ma odjechać.
     Decydują światła na jej końcu po stronie mapy, takie, jakie są przy zapisie mapy: te zwrócone
     do pociągów wyjeżdżających muszą być zielone. Czerwone zamyka wyjazd - wtedy mówi o tym wiersz pod PRZYWIEZ WAGON, pasek stanu
     przy wskazywaniu i **Sprawdź tory**, a w grze pociąg staje przy nim jak wszędzie. Zaznacz
     światło i naciśnij **T**, żeby było zielone. (Cel **PUNKT** dalej działa w dowolnym miejscu toru.)
  4. Jeśli chcesz, dodaj **WAGON STRACONY** do PRZEGRANA, GDY (utrata wagonu to przegrana) i usuń
     POKONAJ WROGA, jeśli wygrywać ma tylko ucieczka; potem napisz zadania na stronie MISJA.
  5. Wypróbuj to przez Uruchom poziom: wywieź wagon za światła - misja jest wygrana.

  Jak zrobić misję „ucieknij z zębatką, zanim wróg ją odbierze”:
  1. Zrób mapę jak wyżej, z wagonem z zębatką, który ma wyjechać wyjazdem.
  2. Pod PRZYWIEZ WAGON ustaw **GDY ZNISZCZONY** na **LEZY** i dodaj **LADUNEK ZABRANY** do PRZEGRANA, GDY.
  3. Daj graczowi wagon naprawczy z minami, w pociągu z zębatką albo tuż za nim, żeby dało się
     podnieść utraconą zębatkę.
  4. W panelu przyjazdów dodaj pociąg wroga z wagonem naprawczym (i kilkoma działami) na wjeździe,
     którym nadjeżdża pościg. **KIEDY** - **GDY LADUNEK UPUSZCZONY**, **POTEM** - **ZABIERA LADUNEK**.
     Za każdym upuszczeniem zębatki przyjeżdża po nią jeden taki pociąg.
  5. Napisz zadania, na przykład „Ucieknij z zębatką. Jeśli spadnie, odbierz ją, zanim zrobi to
     wróg!”, i wypróbuj przez Uruchom poziom: zestrzel własny wagon z zębatką i ścigaj się z pociągiem
     wroga do ładunku.
- **Zadania**, teksty **zwycięstwa** i **porażki** oraz **odprawa** (linia `---` zaczyna następną
  stronę). Okno pokazuje ich pierwsze linie, a **EDYTUJ...** otwiera nad grą okienko do pisania (OK
  zostawia tekst, Anuluj go nie zmienia). Przy zapisie mapy teksty są zapisywane wielkimi literami, po
  44 znaki w linii. Strona odprawy mieści 14 linii; dłuższa sama przechodzi na następną stronę.
- **Edytor zapisuje skrypt** (strona SKRYPT) - na start TAK. Edytor trzyma swoje ustawienia w
  oznaczonych blokach skryptu mapy (`<nazwa>.lgc`): od linii `// <editor>`, `// <editor main>`,
  `// <editor arrivals>` i `// <editor tact>` do ich linii `// </editor ...>`. Zapisuje tylko te bloki,
  a to, co napiszesz poza nimi, zostaje. Skrypt bez bloków zostaje nietknięty, ale zapisany pod nową
  nazwą dostaje je.

  Jeśli cały skrypt piszesz sam, wybierz **NIE**. Przy następnym zapisie skrypt dostanie linię
  `// <editor off>` (możesz ją też wpisać sam). Od tej pory żaden zapis, zapis pod nową nazwą ani test
  bez zapisu nie zmienia w nim nic, w tekstach też. Ustawienia w tym oknie są wtedy tylko pokazane, a
  wiersz stanu mówi to wprost. Po powrocie do **TAK** edytor znowu zapisuje swoje bloki.

Misja jest **wygrana**, gdy wróg miał jednostki i nie zostało mu żadnej (każdej armii, która jest
twoim wrogiem: pociągów, działającej fabryki, dział - zob. POKONAJ WROGA wyżej; *w v0.2.14: samej
czerwonej armii, jej pociągów, fabryki i dział fortyfikacji*). Jest **przegrana**, gdy graczowi nie zostało żadnej jednostki ani fabryki.

### 11. Zagraj

Menu → **ZAGRAJ ZAPISANA MAPE** uruchamia grę od nowa tak, jak zacznie ją gracz ze strony map
własnych: najpierw odprawa twojej mapy (tytuł, jej strony i przycisk startu - możesz sprawdzić, czy tekst
się mieści), potem gra jako misja: z odprawą w menu Esc, posiłkami i atakującym wrogiem. Gdy misja się skończy, gra wraca do edytora na twoją mapę.
Żeby wrócić od razu, naciśnij `Esc` i kliknij **WROC DO EDYTORA** (na stronie z odprawą albo na
stronie WYJDZ Z GRY). O niezapisane zmiany edytor najpierw zapyta.

Mapa z błędem w skrypcie (w jej pliku `.lgc` poprawianym ręcznie), przez który gra nie może wczytać
skryptu, się nie uruchomi - ani w TEST BEZ ZAPISU, ani w ZAGRAJ ZAPISANA MAPE. Edytor zostaje na mapie
i podaje błąd (plik, wiersz i co jest nie tak) w wierszu stanu i w komunikacie; dawniej gra się wtedy
zamykała. Otwarta w edytorze, taka mapa jest pokazana bez skryptu, a wiersz stanu to mówi. Popraw
skrypt i spróbuj jeszcze raz.

Uruchomiona ze strony **WLASNE MAPY** (albo od nowa z jej menu Esc) taka mapa też nie zamyka gry: gra
wraca na tę stronę, a błąd widać pod listą. Tak samo przy skrypcie, który zatrzymuje grę w trakcie
mapy: gra uruchamia się wtedy od nowa na tej stronie.

### 12. Zapisz

`Ctrl+S` zapisuje mapę do jej pliku. Jeśli mapa go jeszcze nie ma (mapa kampanii, nowa mapa), edytor
zapyta o nazwę; tak samo przy POLIGONIE i szablonie, które aktualizacja by nadpisała (okno proponuje
`poligon1`, `map1` ..., a jego tytuł mówi dlaczego). Menu → **ZAPISZ MAPE** (Alt+F2) pyta zawsze - tak
zapiszesz mapę pod inną nazwą.

Mapa zapisana jako `maps\<nazwa>\<nazwa>.map` zapisuje się ze skryptem i tekstami i pojawia się na
stronie **WLASNE MAPY** pod swoją nazwą, wielkimi literami (dwie mapy, których nazwy dają ten sam
tytuł, widać jako NAZWA i NAZWA 2). Otworzysz ją znowu przez **WCZYTAJ MAPE** (Alt+F3). Po każdym zapisie
na środku widoku pojawia się na chwilę duże **ZAPISANO** z nazwą pliku mapy, z dźwiękiem kliknięcia
menu.

### 13. Zapis, eksport i udostępnianie

**Eksport.** Menu → **EKSPORT MAPY** pakuje bieżącą mapę - mapę, jej pomalowany teren, skrypt, teksty i
odprawę - do jednego pliku `.zip`. *(wersja testowa)* Do paczki idą też mody, których mapa używa, z ich obrazkami,
dźwiękami i skryptami, więc u znajomego mapa jest cała. Okno zapisu otwiera się na Pulpicie. Najpierw zapisz zmiany (edytor
to zaproponuje). Map kampanii i pustego szablonu nie da się eksportować.

**Import.** Menu → **IMPORT MAPY** bierze taki `.zip` (także spakowany ponownie przez Windows) i dodaje
mapę na stronę **WLASNE MAPY**. Gdy masz już mapę o tej nazwie, edytor zapyta: **Tak** nadpisuje twoją,
**Nie** zostawia obie (nowa dostaje nazwę `<nazwa>_2`), a **Anuluj** przerywa. Potem zaproponuje
otwarcie mapy w edytorze. *(wersja testowa do końca akapitu)* Mapa, która przynosi mody, prosi zamiast tego o uruchomienie gry od nowa i
otwarcie jej wtedy, bo gra wczytuje mody tylko przy starcie. Przychodzą pliki samej mapy - także jej muzyka (`.ogg`) i dane (`.dat`,
`.csv`); film ani program z zipa nie przechodzi. Mapy zawierają skrypty: instaluj tylko mapy od osób, którym ufasz.
Gra blokuje znane sposoby, w jakie skrypt mapy mógłby sięgnąć poza grę, ale to nie piaskownica: zła
mapa nadal może zawiesić grę albo ją wyłączyć.

Mapa to po prostu jej folder: `maps\<nazwa>\` w folderze gry ma mapę (`<nazwa>.map`), jej pomalowany
teren (`<nazwa>.vid`), skrypt (`<nazwa>.lgc`) i teksty. Żeby dać mapę znajomemu ręcznie, wyślij mu cały
folder; on wkłada go do `maps\` w swoim folderze gry i mapa jest na stronie własnych map. Folder
przemianowany w Eksploratorze też działa: gra sama zmienia nazwy plików w środku na nazwę folderu.

**Zmiana nazwy i usuwanie.** Menu → **ZMIEN NAZWE / USUN** daje mapie nową nazwę (folder, pliki, tytuł
na stronie własnych map i nagłówek odprawy idą za nią, a stary folder znika) albo ją usuwa, po pytaniu,
do Kosza. Zapis twojej mapy pod nową nazwą (Menu → **ZAPISZ MAPE**) robi to samo: mapa przenosi się pod
nową nazwę i pod starą nic nie zostaje. Mapa kampanii albo POLIGON zapisane pod nazwą zostają, jak są, a
ty dostajesz własną kopię. Nazwa może mieć do 64 znaków: litery angielskie, cyfry, spacje i znaki dozwolone w
nazwach plików Windows. Nie może to być nazwa folderu gry (`l01`-`l20`, `sandbox`, `template`, `script`,
`outro`).

## 7. Klawisze i narzędzia edytora

**Pasek** (gniazda 1 - 0):

| Klawisz | Narzędzie | |
|---|---|---|
| 1 | Zaznacz | zaznaczanie, przeciąganie, obrót, armia, panel; kliknięcie tam, gdzie nie stoi obiekt, zaznacza wodę *(wersja testowa)* |
| 2 | Usun | kliknięcie usuwa; przeciągnięcie z wciśniętym przyciskiem usuwa wszystko po drodze (jeden krok cofania); Shift+klik na szynie: cały jej odcinek |
| 3 | Tory | kładzie szyny (V: rodzaj, PgUp / PgDn albo Ctrl+kółko: rampa, B: podsypka); MALUJ PODSYPKE maluje podsypkę wzdłuż nich |
| 4 | Linia jednokierunkowa | linia na torze, po której jedzie się w jedną stronę |
| 5 | Fabryka | na ślepym końcu, z linią wyjazdu |
| 6 | Punkt naprawczy | na prostym odcinku, z linią |
| 7 | Fortyfikacja | na torze, uzbrojona |
| 8 / 9 | Semafor zielony / czerwony | obok toru |
| 0 | Wszystkie obiekty | paleta |

**Listwa** (nad paskiem, od lewej): Wysokosc terenu, Malowanie terenu, Woda i lawa, Region, Kopalnia,
Skrzynka z pieniedzmi, Pojazdy, Mosty, Przyjazdy pociagow, Ustawienia misji: narzędzia terenu, rzadziej
stawiane rzeczy, na końcu dwa panele.

**Mosty** (listwa, za Pojazdami; strona pomocy 37). Wciśnij przycisk i ciągnij wzdłuż linii mostu:
kawałki łączą się końcami na jednej wysokości, w jednym kroku cofania. Kliknięcie kładzie jeden kawałek.
W rzędzie wybierasz most (`B`), obrót (`R` / `E`; tylko cztery kierunki, które ten most ma) i
wysokość (`N`):
- **PRZY TORZE** kładzie łańcuch zaczęty blisko toru na linii toru, z pomostem na wysokości szyn
  (gdzie indziej - nad ziemią),
- **NAD ZIEMIA** stawia filary na najniższej ziemi pod mostem; nad wodą pomost stoi wyraźnie wyżej,
  jak mosty na rzekach w misjach, a filary sięgają dna,
- **NA ZIEMI** trzyma most na wysokości ziemi w miejscu, gdzie wciśniesz przycisk. `-` `+` (PgUp / PgDn,
  Shift+kółko) podnoszą go wyżej; tabliczka pokazuje o ile.

`-` `+` (`PgUp` / `PgDn`) podnoszą most wyżej. Wciśnięcie przy końcu mostu go przedłuża. **Kładkę**
rysuje się jak tor, także z łukami; unosi się na wodzie. Na płaskim terenie most na wysokości toru
stoi w ziemi, więc połóż pod nim wodę (Woda i lawa) albo obniż teren. Wysokość terenu nigdy nie rusza
mostu: obniżanie, wyrównywanie czy wygładzanie ziemi pod nim zostawia każdy most (i szyny na nim) tam,
gdzie był. Czy podnosisz ziemię przez most, to już twoja sprawa. **NA MOSTY** w narzędziu Tory
(domyślnie włączone) kładzie szyny biegnące nad pomostem mostu łukowego albo przęsła na ten pomost.

**Klawisze:**

| Klawisz | Co robi |
|---|---|
| kółko | powiększenie nad mapą; nad paskiem i jego wierszami nic; w pomocy i palecie: strony |
| Ctrl+0 | powiększenie z powrotem na 100 % |
| Menu: KOLKO: POWIEKSZENIE / NARZEDZIE *(wersja testowa)* | zamienia to, co w edytorze robią kółko i Ctrl+kółko (wiersze niżej są dla POWIEKSZENIA) |
| R / E, Ctrl+kółko | obrót o jeden kierunek obiektu (R w prawo, E w lewo); zawraca pociąg (E: tylko zaznaczony wagon), wrak na torze, semafor przy torze, a w narzędziu Linia jednokierunkowa linię. Fabryka i punkt naprawczy stoją wzdłuż swojego toru; punkt naprawczy R / E zawraca (strona pomocy 15). Zaznaczenie z szynami albo kilku rzeczy obraca się całe o ćwierć obrotu (strona pomocy 43; gdy nic nie zaznaczono: kopia, do Ctrl+V). W narzędziu Tory, gdy odcinek jest zaczęty: R / E następna / poprzednia droga odcinka |
| K (w v0.2.14: A) | następna armia (wszystkiego, co zaznaczone); przy stawianiu: armia następnego obiektu |
| A / Ctrl+A *(wersja testowa)* | aktywność zaznaczonego wagonu / całego jego składu, jak w grze |
| T | semafor czerwony / zielony; na linii: pchanie tak / nie |
| L / Shift+L | linia przy zaznaczonym semaforze: wpuszcza / zatrzymuje |
| Del / Shift+Del | usuń / usuń cały pociąg albo odcinek; zaznaczoną wodę z jej efektami i regionem rozprysku |
| Ctrl+Z / Ctrl+Y | cofnij / ponów |
| C | na końcu zaznaczonego wagonu najbliżej kursora: odczep tam albo doczep następny pociąg na torze; z ramką wagonów: wyjmij je (w v0.2.14: U / Shift+U odczepiają, C doczepia) |
| `[` `]` | następny obiekt w rzędzie nad paskiem, następna tekstura |
| `<` `>` | odstęp dekoracji |
| Ctrl+kółko, `+` `-` | rozmiar pędzla (Wysokosc terenu, Dekoracje, Malowanie, Woda), promień rozrzucania |
| Shift+kółko | wysokość, tak jak PgUp / PgDn (ząbek: 4, poziom wody 1); Malowanie, podsypka, Wysokosc terenu: rozmiar pędzla |
| M | Wysokosc terenu: następny tryb (podnieś/obniż, wyrównaj, wygładź, rampa, nierówności) |
| H | poziomice terenu przy każdym narzędziu |
| B | podsypka pod nowymi torami; na zaznaczonej linii: linia jej budynku albo niczyja; Mosty: most |
| V | rodzaj nowych szyn |
| PgUp / PgDn | wysokość tego, na czym działa narzędzie, o 4 (z Shiftem o 16): zaznaczony obiekt; przy stawianiu: obiekt do postawienia, kalkomanie; Mosty: ich wysokość ponad wybraną; narzędzie Tory: następna szyna wznosi się / opada (także Ctrl+kółko); zaznaczona woda: jej poziom, o 1 (z Shiftem o 4); Woda i lawa z PROSTOKATEM: POZIOM nowej wody, o 1 (z Shiftem o 4). Niezależnie od KOLKO: POWIEKSZENIE / NARZEDZIE |
| Home | zaznaczony obiekt z powrotem na ziemi; zaznaczona woda tuż nad terenem pod jej środkiem; przy stawianiu: obiekt stanie na ziemi; Mosty: nic ponad |
| Ctrl+C / Ctrl+V / Ctrl+D | kopiuj zaznaczony obiekt / wstaw go pod wskaźnikiem / powiel obok oryginału; zaznaczoną wodę też (w tym edytorze) |
| Ctrl+M / Ctrl+Shift+M | odbij zaznaczone lewo-prawo / góra-dół (gdy nic nie zaznaczono: kopię, do Ctrl+V) |
| Ctrl+G | stawianie na siatce (jej rozmiar jest w rzędzie) |
| N | stawianie na linii pobliskiego toru |
| J / Shift+J | Sprawdź tory (menu): następne / poprzednie miejsce |
| Q | stawianie: obrót taki, jak widać, albo losowy |
| X | stawianie: pojedynczo albo rozrzut przeciąganiem (dla wybranego obiektu) |
| G | narzędzie Tory: teren pod wznoszącymi się szynami bez zmian / podniesiony łagodnie / ostro |
| W | woda, bagno albo lawa |
| S | semafory zaznaczonej linii (narzędzie Linia jednokierunkowa); Woda i lawa: KSZTALT, pędzel albo prostokąt |
| Shift (z pędzlem) | usuwanie |
| Esc, prawy przycisk | powrót do Zaznacz; anulowanie zaczętego odcinka toru; zamknięcie panelu. Esc, gdy nic nie jest w toku: menu edytora |
| środkowy przycisk | przeciąganie mapy; w narzędziu Tory kliknięcie usuwa szynę pod kursorem (także na rozjeździe) |
| Ctrl+R | TEST BEZ ZAPISU: uruchom mapę tutaj / wróć do edytora |
| F1 | pomoc, od spisu treści |
| Ctrl+S | zapisz mapę |
| Alt+F2 / Alt+F3 | zapisz pod nazwą / wczytaj |

## 8. Pytania i problemy

- **Gra się nie uruchamia albo instalator nie znajduje Locolanda.** Locoland musi być zainstalowany
  przez Steam (w dowolnym języku).
- **Windows blokuje grę** (Inteligentna kontrola aplikacji, Smart App Control: okno z "0xc0e90002" albo
  plik zablokowany bez możliwości uruchomienia). Nasze pliki nie są jeszcze podpisane, więc każda nowa
  wersja jest dla niej nowym plikiem. Jedyny sposób dziś to wyłączyć Inteligentną kontrolę aplikacji
  (Zabezpieczenia Windows > Kontrola aplikacji i przeglądarki > Ustawienia Inteligentnej kontroli
  aplikacji); Windows nie pozwala tam dopuścić jednego programu. W niektórych wersjach Windows nie da
  się jej potem włączyć z powrotem bez resetu Windows, więc to twoja decyzja. Sam Defender zostaje
  włączony.
- **Gdzie są moje mapy?** W `maps\` folderu gry (C:\Users\<ty>\Games\OpenLocoland), każda w swoim
  folderze; strona własnych map sama je znajduje (`maps\custom.lst` to własna lista gry). **Folder
  gry** w okienku startowym (obok Zgłoś problem) otwiera ten folder, z `maps\`, `mods\` i `music\`, w
  Eksploratorze.
- **Coś poszło nie tak.** Uruchom grę i kliknij **Zgłoś problem** w okienku startowym. Na pulpicie
  pojawi się plik zip z logami gry, a gra zapyta, czy otworzyć w przeglądarce stronę GitHuba do
  zgłoszenia problemu. Opisz tam, co się stało i jak to powtórzyć, i dołącz zip.

  W zipie są logi z `logs\` folderu gry i podsumowanie: wersja OpenLocoland, twoja kopia gry, Windows,
  karta graficzna i jej sterownik, ustawienia. Nie ma w nim twojej nazwy (folder użytkownika jest
  zapisany jako `<user>`) ani zapisów gry czy map. Nic nie jest wysyłane samo. Po awarii okienko
  startowe samo to zaproponuje, raz. Bez GitHuba wyślij zip na Discordzie projektu.
- **Pełny ekran.** Działa, ale lepiej sprawdzony jest tryb okna. Jeśli ekran zostaje czarny, odznacz
  „Pełny ekran” w okienku startowym.
- **Obraz wygląda źle** *(wersja testowa)*. Spróbuj najpierw okna, potem innej warstwy rysowania (niżej), i daj nam znać
  przez **Zgłoś problem** - w zgłoszeniu widać, która warstwa rysowała.

### Inne warstwy rysowania

*(wersja testowa: cała ta część.) W v0.2.14 gra rysuje przez dołączony do niej dgVoodoo2, a lista
Grafika w okienku startowym wybiera Automatycznie, DirectX 12 albo DirectX 11; nic z tego, co niżej,
jej nie dotyczy.*

Gra rysuje obraz przez *warstwę rysowania*. Nasza, **LocoFixDraw**, jest w grze i tylko ją wspieramy. Do
wersji 0.2.14 OpenLocoland rysował zamiast niej przez **dgVoodoo2** autorstwa Dege, a tę samą robotę
umieją też inne programy. Jeśli nasza sprawia ci kłopot na twoim komputerze, możesz spróbować którejś z
nich - na własną odpowiedzialność: to cudzy program, działa z uprawnieniami gry i nie pomożemy przy nim.
Żadnej nie pobieramy ani nie udostępniamy; bierz je z ich własnych stron.

**Folder `draw`.** Każda warstwa mieszka we własnym folderze w `draw\` folderu gry (**Folder gry** w
okienku startowym otwiera folder gry): na przykład `draw\dgVoodoo\`. Lista Grafika w okienku startowym
pokazuje każdy taki folder po nazwie, pod LocoFixDraw. Aktualizacja z wersji 0.2.14 albo starszej już
przeniosła twoje dgVoodoo2 do `draw\dgVoodoo\`, więc możesz do niego wrócić na liście; jeśli było tam
wybrane DirectX 11 albo 12, aktualizacja sama wybrała je z powrotem.

**Dodanie dgVoodoo2 z okienka startowego.** Ostatnia pozycja listy Grafika, **Kłopoty z obrazem lub
stabilnością? Spróbuj dgVoodoo2...**, otwiera małe okno, które prowadzi przez całość. Tej pozycji nie ma, gdy gra
ma już dgVoodoo2: wtedy wystarczy wybrać z listy **dgVoodoo**:

1. **Otwórz stronę** otwiera w twojej przeglądarce stronę dgVoodoo2,
   [dege.freeweb.hu/dgVoodoo2](https://dege.freeweb.hu/dgVoodoo2/). Pobierz tam najnowszy zip.
2. **Wybierz zip...** - wskaż pobrany zip (okno zaczyna w folderze Pobrane) albo upuść zip na okno.
3. Okienko startowe wyjmuje z zipa dwa 32-bitowe pliki potrzebne grze (`MS\x86\DDraw.dll` i
   `MS\x86\D3DImm.dll` - Locoland to gra 32-bitowa), kładzie je do `draw\dgVoodoo\` z ustawieniami,
   których używał OpenLocoland, i wybiera dgVoodoo2 na liście. Nic z zipa nie jest uruchamiane. Kliknij
   OK, żeby na nim grać; żeby wrócić, wybierz LocoFixDraw.

Jeśli w `draw\dgVoodoo\` już jest jakieś dgVoodoo2, okno zapyta, zanim je zastąpi, a jego
`dgVoodoo.conf` zostanie, jak jest. Powie też wprost, gdy plik nie jest zipem, nie jest zipem dgVoodoo2
albo ma tylko pliki 64-bitowe.

**Ręcznie**, dla dgVoodoo2 albo każdej innej warstwy:

1. Zrób folder `draw\dgVoodoo` w folderze gry (nazwa folderu jest dowolna).
2. Skopiuj do niego z folderu `MS\x86` zipa `DDraw.dll` i `D3DImm.dll`.
3. Nieobowiązkowo: plik tekstowy `layer.ini` w tym samym folderze, żeby lista pokazała nazwę, jaką
   lubisz:

       [layer]
       name = dgVoodoo 2.87
       file = DDraw.dll

   Bez niego lista pokazuje nazwę folderu, a używany jest plik `DDraw.dll`.
4. Uruchom grę, wybierz ją w Grafice i kliknij OK. Żeby wrócić, wybierz LocoFixDraw.

Ustawienia samego dgVoodoo2 to jego `dgVoodoo.conf` w tym folderze; zapisuje go jego panel
(`dgVoodooCpl.exe` z zipa). OpenLocoland używał: skalowania „rozciągnij, zachowaj proporcje”, pełnego
ekranu „fake” (okno wielkości ekranu), głębi pulpitu 16 bitów, bez znaku wodnego.

**Inne warstwy.** Tak samo działa każdy program, który przychodzi jako 32-bitowy `DDraw.dll` do
DirectDraw 7 i Direct3D 7, na przykład [dxwrapper](https://github.com/elishacloud/dxwrapper) albo
[DDrawCompat](https://github.com/narzoul/DDrawCompat). Tych z Locolandem nie próbowaliśmy.

**Gdy nic nie rysuje.** Jeśli LocoFixDraw w ogóle nie może ruszyć na komputerze (brak Direct3D 11, nawet
programowego), gra to powie i będzie rysować przez pierwszą warstwę z `draw\`, a gdy żadnej nie ma -
przez DirectDraw samego Windowsa.

**Kopia zainstalowana jak jest** (inny plik programu: włoskie CD, angielska beta/demo) nie ma żadnych
zmian OpenLocoland, więc nie ma też LocoFixDraw ani folderu `draw`. DirectDraw samego Windowsa słabo
rysuje tę grę, więc tam włóż DLL-e warstwy wprost obok `Locoland.exe` - `DDraw.dll` i `D3DImm.dll`
dgVoodoo2. Aktualizacja zostawia na miejscu dgVoodoo2, które położył tam starszy OpenLocoland.

## 9. Gra wieloosobowa (eksperymentalna)

*(wersja testowa: cały rozdział. W v0.2.14 przycisk gry wieloosobowej jest wyłączony.)*

Dwie strzałki w bocznej kolumnie menu otwierają stronę **GRA WIELOOSOBOWA**: mecz dwóch graczy, każdego na
swoim komputerze, jeden przeciw drugiemu. To pierwsza, testowa wersja, więc spodziewaj się
niedoróbek - i daj nam znać, co znajdziesz.

**Czego potrzebujecie obaj.**
- Tej samej wersji OpenLocoland na obu komputerach (jest napisana w prawym dolnym rogu menu głównego).
  Język gry może być inny: gra polska i angielska zagrają ze sobą.
- Dwóch komputerów w jednej sieci lokalnej - w domu: podłączonych do tego samego routera - albo każdego
  z połączeniem z internetem (zob. „Przez internet” niżej). Nie ma poczekalni: ten, kto dołącza, wpisuje
  adres hosta albo kod od hosta. VPN, który łączy dwa komputery w jedną sieć, może też zadziałać, ale
  tego nie sprawdzaliśmy.
- Jednej z dwóch map, każda zrobiona tak samo po obu stronach, dla dwóch graczy:
  - **PERMAFROST**, zamarznięta równina misji 17. Każdy zaczyna z dużą lokomotywą z wagonem z miotaczem
    ognia, która wjeżdża z krawędzi mapy. Fabryki nie budują tu Kamikaze, Nuclear Mortar ani Nuclear
    Missile.
  - **CLIFFWOOD**, zielone łąki i urwiska misji 5, z rzeką między bazami i mostem przez nią na północy
    i na południu. Każdy zaczyna z małą lokomotywą między dwoma wagonami z działem, która wjeżdża
    z krawędzi mapy.

Strona GRA WIELOOSOBOWA pyta najpierw, jak jesteście połączeni: **SIEĆ LOKALNA** czy **INTERNET**. Następna
strona ma **ZAŁÓŻ GRĘ** i **DOŁĄCZ DO GRY** dla wybranej drogi.

**Zakładanie gry w sieci lokalnej.** Wybierz **SIEĆ LOKALNA**, potem **ZAŁÓŻ GRĘ**, i wypełnij wiersze (strzałki w górę
i w dół albo kółko myszy wybierają wiersz, w lewo i w prawo go zmieniają, Enter wykonuje, Esc cofa o
stronę):
- **HASŁO** - od 10 do 32 liter, cyfr lub znaków, najlepiej takie, którego nie używasz nigdzie indziej.
  Podaj je drugiemu graczowi. Samo hasło nigdy nie idzie przez sieć, a silne chroni wasz czat przed
  podsłuchem.
- **PORT** - 7790. Zmień go tylko wtedy, gdy ten port zajmuje inny program.
- **MAPA** - PERMAFROST albo CLIFFWOOD (SANDBOX, też na liście, to goły poligon edytora), a także każda twoja
  mapa zrobiona mapą meczu: w edytorze map Menu → **USTAWIENIA MISJI**, strona MULTIPLAYER, **MAPA MECZU** TAK, potem
  zapisz mapę - zapis mówi wtedy, że jest na liście ZAŁÓŻ GRĘ. Strzałki w lewo i w prawo wybierają mapę, z Shiftem
  po dziesięć. Nazwa mapy musi mieć angielskie litery i cyfry bez spacji (inaczej Menu → **ZMIEN NAZWE / USUN**; edytor i ta
  strona o tym mówią). Drugi gracz potrzebuje tej samej mapy, tak samo przełączonej: daj mu ją (Menu → **EKSPORT
  MAPY**), niech ją zaimportuje (Menu → **IMPORT MAPY**) albo włoży jej folder do `maps\`. Nic z mapy nie idzie przez
  sieć; gdy dołączający jej nie ma, jego strona podaje mapę i mówi, co zrobić.
- **TEMPO** - szybkość gry, od 0,5 do 2,0.
- **PIENIĄDZE** - pieniądze każdej armii na start, po równo dla obu.

Potem **ZAŁÓŻ**. Strona pokazuje **TWÓJ ADRES:** - adresy tego komputera z portem, na przykład
`192.168.1.20:7790` - i czeka na drugiego gracza. Podaj mu adres z twojej sieci domowej (zwykle zaczyna
się od `192.168.` albo `10.`). **ANULUJ** przestaje czekać.

Przy pierwszym założeniu gry **Windows zapyta, czy przepuścić grę przez zaporę**, i nazwie ją
**„Steam Application”**. Zezwól - w domu wystarczą sieci prywatne - inaczej drugi gracz się do ciebie nie
połączy. Jeśli to okno zostało zamknięte, poszukaj „Steam Application” w ustawieniach zapory Windows, w
„Zezwalaj aplikacji na dostęp przez zaporę”.

**Dołączanie w sieci lokalnej.** Wybierz **SIEĆ LOKALNA**, potem **DOŁĄCZ DO GRY**, wpisz **ADRES** hosta (na przykład `192.168.1.20`; `:port`
dopisz tylko wtedy, gdy host zmienił go z 7790) i **HASŁO**, potem **DOŁĄCZ**. Kiedy obie gry udowodnią
sobie nawzajem, że znają hasło, obie uruchomią się od nowa prosto w mecz. Host dowodzi pierwszą armią,
dołączający drugą.

**Przez internet.** Dwóch graczy, którzy nie są w jednej sieci, spotyka się przez kod zamiast adresu.
Nikt nie otwiera portu w routerze ani w zaporze: obie gry łączą się na zewnątrz, z serwerem spotkań, a
potem z przekaźnikiem, który przekazuje mecz między nimi.
- Obaj gracze wybierają **INTERNET**, a potem ten sam **serwer gry** z listy. Gra nie łączy się
  z żadnym serwerem, zanim go nie wybierzesz - serwer widzi adres każdego, kto się z nim łączy. Po wyborze
  strona pokazuje nazwę serwera i **PING** - ile czasu jego przekaźnik odpowiada twojemu komputerowi, w
  tysięcznych sekundy (`---`: teraz nie odpowiada). Gracze na różnych serwerach się nie spotkają: umówcie
  się najpierw na jeden, najlepiej ten z niskim pingiem u was obu.
- Host wybiera potem **ZAŁÓŻ GRĘ**, ustawia mapę, tempo i pieniądze, potem **ZAŁÓŻ**. Strona pokazuje
  serwer i **KOD DOŁĄCZENIA:** - liczbę i trzy razy po cztery litery lub cyfry, na przykład `7/K3XM/9TQ4/H7WB`. Podaj go
  drugiemu graczowi drogą, której ufasz (rozmowa, komunikator); nie ma w nim 0, O, 1, I ani L, więc
  żadnego znaku nie da się wziąć za inny. Hasła nie ma: kod jest hasłem, nowym dla każdej gry, i kto
  go zna, może zająć miejsce drugiego gracza.
- Drugi gracz wybiera na tym samym serwerze **DOŁĄCZ DO GRY**, wpisuje kod w polu **KOD DOŁĄCZENIA:**, potem **DOŁĄCZ**.
  Małe litery są równie dobre jak wielkie, a myślnik albo spacja między częściami - jak ukośnik.

  ![DOŁĄCZ DO GRY przez internet, wpisany kod](img/multiplayer-internet-pl.jpg)

Kod wystarcza na jedną próbę. Gdy ktoś przyjdzie ze złym kodem, inną wersją albo inną mapą, strona hosta
to napisze i pokaże nowy kod: podaj ten nowy. Sam mecz jest szyfrowany między dwiema grami kluczem
zrobionym z kodu, tak jak mecz w sieci lokalnej kluczem z hasła; serwery po drodze widzą tylko, kto się
łączy i ile danych przesyła, nie rozkazy ani czat. Na liście są publiczne serwery projektu
magic-wormhole, używane na warunkach ich gospodarzy: własne serwery projektu, prowadzone przez jego autora
Briana Warnera, i serwery Least Authority pod dwiema nazwami, które nadaje im ta firma (Destiny i Winden -
jedna maszyna, ale gra ma je za dwa serwery). Każdy rozkaz idzie przez przekaźnik, więc gra odpowiada trochę
później niż w sieci lokalnej - tym później, im dalej przekaźnik jest od was obu.

Własną listę wpisuje się do `OpenLocoland.json` w folderze gry, zamiast listy gry - obaj gracze potrzebują
tego samego wpisu. Ten plik już tam jest: Setup trzyma w nim zapis instalacji. Zostaw to, co w nim jest,
i dopisz obok klucz `"wormholeServers"`, tak żeby plik został poprawnym JSON-em (bez komentarzy); nie
zastępuj pliku i nikomu go nie wysyłaj. Aktualizacja gry zapisuje plik od nowa, więc po niej dopisz wpis
jeszcze raz:

```json
{
  "wormholeServers": [
    { "name": "Nasz serwer", "mailbox": "wss://mailbox.example.org/v1", "relay": "tcp://relay.example.org:4001" }
  ]
}
```

`name` to najwyżej 32 zwykłe znaki (bez polskich liter), `mailbox` - serwer Mailbox projektu magic-wormhole
(`wss://`, albo `ws://` bez szyfrowania spotkania), `relay` - Transit Relay (`tcp://host:port`, albo
`wss://` / `ws://` dla takiego, który przyjmuje połączenia WebSocket). Czytanych jest do 16 wpisów; błędny
jest pomijany i wymieniony w `logs\LocoFix.log`. Jak postawić własny taki serwer:
[multiplayer/own-server.md](multiplayer/own-server.md) (po angielsku).

**W meczu** grasz jak w misji, z kilkoma różnicami:
- Przegrywa strona, której nie zostały żadne jednostki ani fabryki; obie naraz to remis.
- Twoje menu pod Esc nie zatrzymuje gry - drugi gracz gra dalej i widzi "Drugi gracz jest w menu" - i nie
  ma restartu ani kodów. Gdy obaj macie otwarte menu, gra staje dla obu, z napisem **PAUZA** na dole, i rusza,
  gdy tylko jeden z was je zamknie. W meczu menu nie
  przyciemnia mapy.
- **P** prosi o pauzę: drugi gracz widzi "Drugi gracz prosi o pauzę - P: zgoda". Gdy on też naciśnie P, gra
  staje dla obu w tej samej chwili; gdy nie zrobi tego w 15 sekund, prośba znika, a poprosić znowu można po
  chwili. Ponowne P wycofuje prośbę. W pauzie każdy z was naciska P, żeby grać dalej, i gra najpierw odlicza
  3, 2, 1 na obu ekranach. W pauzie można się rozglądać - przesuwać i przybliżać widok, używać minimapy,
  zaznaczać swoje pociągi, czytać podpowiedzi, pisać na czacie, otworzyć menu pod Esc - ale nie można wydawać
  rozkazów. Pauza nie ma limitu czasu i każdy z was może w każdej chwili wyjść z meczu z menu pod Esc. W
  linijce czatu P to zwykła litera.
- **Tab** otwiera linijkę czatu na dole ekranu: pisz, **Enter** wysyła, **Esc** albo Tab zamyka. Linijka
  mieści do 100 znaków, zwykłe litery bez polskich znaków.
- Na początku meczu tabelka klawiszy pokazuje się na górze ekranu na 12 sekund; **F1** pokazuje ją znowu
  na 8 sekund i od razu chowa (nie przy wybranej fabryce: tam F1 buduje). Kiedy piszesz na czacie, F1
  jej nie rusza.
- Wyjście z meczu kończy go dla obu. Połączenie zerwane w trakcie meczu (kabel, zmiana Wi-Fi, przekaźnik,
  który je zrzucił) jest nawiązywane od nowa: gra stoi, a małe okienko mówi, że utracono połączenie z
  drugim graczem i która to próba, z przyciskiem **Opuść mecz**; próby trwają do trzech minut, a mecz
  idzie dalej od miejsca, w którym stanął. Gdy żadna się nie uda (albo po dziesięciu takich przerwach w
  jednym meczu), mecz się kończy.
- Ekran końca meczu przechodzi dalej tylko po kliknięciu jego przycisku (nie spacją, Enterem ani Esc),
  więc linijka czatu go nie zamknie.

Po meczu obie gry wracają na stronę GRA WIELOOSOBOWA, która mówi, jak się skończył: „Mecz wygrany.”,
„Mecz przegrany.”, „Mecz zakończył się remisem.”, „Mecz opuszczony.” albo „Drugi gracz opuścił mecz.”

**Kiedy dołączenie się nie udaje**, strona mówi dlaczego, w ostatnich linijkach:
- „Złe hasło.” - wpisz je jeszcze raz, dokładnie tak, jak napisał host.
- „Komputer hosta odrzucił połączenie: gra nie jest tam hostowana albo jest na innym porcie.” - komputer
  hosta odpowiedział, ale żadna gra tam nie czeka: host nie kliknął jeszcze ZAŁÓŻ albo port jest inny.
- „Brak odpowiedzi pod tym adresem...” - nic nie wróciło: zapora hosta nie przepuszcza gry (zob. wyżej) albo
  adresu nie da się stąd osiągnąć. Z VPN-em, np. Radmin, wpisz adres hosta w VPN-ie (strona hosta pokazuje go
  wśród jego adresów), nie jego adres domowy.
- „Nikt tam nie odpowiada - czy gra jest założona, a adres i port dobre?” - to samo, gdy gra nie umie
  powiedzieć, które z dwóch.
- „Coś tam odpowiada, ale to nie założona gra OpenLocoland.” - adres albo port prowadzi do innego
  programu.
- „Host ma OpenLocoland v0.2.15, ta gra v0.2.14: obaj gracze potrzebują tej samej wersji.” - zaktualizuj
  starszą („Host ma inną wersję gry.”, gdy gra hosta jest starsza niż ta strona). „Obie gry to v0.2.15, ale ich
  LocoFix.dll albo Locoland.exe się różnią” - jedną z nich zmieniono: uruchomcie Setup tej wersji jeszcze raz
  na obu komputerach.
- „Nie masz mapy tej gry” - host gra na mapie, której twoja gra nie ma.
- „Host nie udowodnił, że zna hasło - to nie ta gra.” - sprawdź adres.
- „Host zamknął połączenie.” - host anulował albo jego gra się zamknęła.
- „Zły kod.” - litery i cyfry kodu nie są tymi od hosta; host ma teraz nowy kod, poproś o niego.
- „Pod tym kodem nie czeka żadna gra - czy kod jest dobrze wpisany, a host nadal czeka?” - pod liczbą z
  początku kodu nie czeka żaden host.
- „Serwer spotkań nie odpowiada - czy jest połączenie z internetem?” - ten komputer nie może połączyć się
  z serwerem spotkań; tak samo kończy się zapora, która nie wypuszcza niczego do internetu.

Strona hosta też zapisuje nieudane próby: „Gracz podał złe hasło”, „Przyszedł gracz z inną wersją gry”,
„Gracz, który przyszedł, nie ma tej mapy” - każda z adresem, z którego przyszedł (przy innej wersji: wersja tamtego gracza) - i słowa o plikach, które się różnią, tak jak ma je strona dołączającego, z wierszem ZGŁOŚ PROBLEM (błąd może być w kopii hosta). Po trzecim
złym haśle hostowanie się kończy („Trzy razy podano złe hasło.”), tak jak przez internet po trzech graczach
z rzędu, którzy przyszli ze złym kodem, inną wersją albo inną mapą: wybierz **ZAŁÓŻ GRĘ** jeszcze raz - przez
internet dostaniesz wtedy nowy kod. „Nie da
się otworzyć portu (używa go inny program?)” znaczy, że port jest zajęty: wybierz inny i powiedz o nim
dołączającemu.

**Gdy obie gry nie są takie same.** Zanim mecz się zacznie, obie gry porównują pliki, z którymi mecz się
gra: mapę i jej skrypt, skrypty, które skrypt mapy wciąga, obiekty gry (`objects.res`) i używane mody. Muzyka,
teksty, obrazy widoczne tylko w menu, skrypty, których żaden poziom nie używa, i nieużywane mody się nie
liczą, tak samo jak język. Gdy coś się różni, strona to nazywa - pierwsze trzy pliki, w czyjej grze są zmienione
i co zrobić - na przykład:

„GRA DRUGIEGO GRACZA MA ZMIENIONE SKRYPTY: MAPS\SCRIPT\TRAIN.LGC. NIECH DRUGI GRACZ URUCHOMI SETUP JESZCZE
RAZ: PRZYWRÓCI PLIKI GRY; MAPY, WYNIKI I POSTĘPY ZOSTANĄ.”

- *Twoja gra* albo *gra drugiego gracza ma zmienione ...* - plik różni się od tego, który położył Setup:
  najczęściej mod albo mapa skopiowane na własne pliki gry. Setup uruchomiony jeszcze raz w tym samym
  folderze przywraca pliki gry; twoje własne mapy, tabele wyników i postępy w kampanii zostają, jak są.
  Wraca też mapa gry, którą zastąpiłeś własną kopią.
- *Gry mają różne pliki mapy* - obie mają różne kopie mapy meczu: skopiuj mapę hosta drugiemu graczowi
  albo niech obaj używają tej, którą zainstalował Setup.
- *Mody tylko w twojej grze / tylko w grze drugiego gracza / w innej wersji* - używajcie tych samych modów
  (folder `mods`, pole **Mods** w okienku startowym).
- *... choć obie są takie, jak zainstalował je Setup* - to błąd gry, nie twój: wyślij nam proszę zgłoszenie
  przyciskiem **ZGŁOŚ PROBLEM** (niżej).

Kilka rzeczy da się porównać dopiero po wczytaniu mapy - obrazy obiektów mapy i skrypty tak, jak gra je
skompilowała; gdy one się różnią, obie gry startują, od razu wracają na stronę gry wieloosobowej, a strona mówi
to samo, tymi samymi słowami.

Po każdej takiej sytuacji strona gry wieloosobowej - u dołączającego i u hosta - ma wiersz **ZGŁOŚ PROBLEM**:
kładzie zip na pulpicie (`OpenLocoland-mp-report-...zip`) i pyta, czy otworzyć na GitHubie stronę nowego
zgłoszenia. Dołącz proszę zipy **obu graczy** do jednego zgłoszenia: są w nich logi trzech ostatnich meczów,
odrzucone próby z listami plików obu stron, które się różniły, i lista plików tej kopii, które mecz porównuje -
bez nazwiska, adresu, hasła i kodu. **Zgłoś problem** w okienku startowym kładzie te same pliki do swojego zipa.

**Dwie gry na jednym komputerze.** Żeby spróbować samemu, skopiuj cały folder gry (**Folder gry** w
okienku startowym go otwiera) w inne miejsce i uruchom `Locoland.exe` w każdym z dwóch folderów. W
jednym załóż grę, w drugim dołącz pod adres `127.0.0.1`. Oba okna działają obok siebie; klawisze i
mysz bierze to, w które klikniesz.

**Jeśli mecz kończy się rozjazdem (desync).** Oba komputery liczą całą bitwę same i przez cały czas ją
porównują. Jeśli gry przestaną się zgadzać (*desync*), mecz nie może iść dalej: kończy się na obu
komputerach naraz, a każda gra kładzie na swoim pulpicie zip (`OpenLocoland-desync-host-...zip` albo
`OpenLocoland-desync-join-...zip`), mówi o tym w małym okienku i pyta, czy otworzyć na GitHubie stronę
nowego zgłoszenia - tak jak **Zgłoś problem**; potem gra się zamyka. Załóżcie jedno zgłoszenie i
dołączcie do niego zipy **obu graczy** - dopiero razem pokazują, gdzie gry się rozeszły. Zipy mają logi
gry, nie twoje imię: folder użytkownika jest zapisany jako `<user>`, a adresy sieciowe i słowa z czatu
są pominięte.

---

OpenLocoland jest projektem nieoficjalnym; Locoland należy do właścicieli praw (Gromada, ESDigital
Games, Alawar). Rysuje przez własną warstwę, LocoFixDraw; do wersji 0.2.14 do grafiki na dzisiejszym
Windowsie używał dgVoodoo2 autorstwa Dege.
