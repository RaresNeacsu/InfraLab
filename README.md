# InfraLab

InfraLab simulates request routing, queues, and processing on configurable servers.
Use it to compare routing strategies, test capacity, or measure how closely the
simulation matches a local HTTP service.

## Quick start

Requires CMake 3.28+ and a C++23 compiler. Run from the repository root:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug --parallel 6
ctest --test-dir build -C Debug --output-on-failure
```

The commands below assume a single-config build. For a multi-config build,
look for the executables in `build/Debug/` and use the `.exe` suffix on Windows.

### Run a simulation

```sh
./build/oop_main
./build/oop_main assets/custom/requests_burst.json least-loaded
./build/oop_main assets/custom/requests_overload.json fastest
```

Enter a time limit in seconds. The default routing is `round-robin`.
Servers come from `assets/custom/servers.json`, and the default traffic is
`assets/custom/requests_normal.json`. The terminal shows intermediate states.
The final report is saved to `assets/simulation_report.txt`.

### Compare two server configurations

```sh
./build/oop_main --compare assets/custom/server_types/servers_mixed.json \
  assets/custom/server_types/servers_upgraded.json assets/custom/server_types/requests.json

./build/oop_main --compare assets/azure_2021/servers_4_workers.json \
  assets/azure_2021/servers_8_workers.json assets/azure_2021/requests.json
```

Enter one time limit for both runs. Both use round robin and the same traffic.
The report is saved to `assets/comparison_report.txt`. Omit the traffic path to
use the normal dataset. See the [Azure trace notes](assets/azure_2021/README.md)
for how invocation times and durations are converted.

### Validate the model with real HTTP

From the repository root, configure a separate build directory for the benchmark:

```sh
cmake -S . -B build/http-benchmark -DCMAKE_BUILD_TYPE=Debug
cmake --build build/http-benchmark --target infralab_benchmark --config Debug --parallel 2
./build/http-benchmark/infralab_benchmark 45 3
```

For Visual Studio, run `.\build\http-benchmark\Debug\infralab_benchmark.exe 45 3`
from PowerShell after the build.

The arguments are requests per scenario (20–500, default 120) and repetitions
(1–30, default 3). The C++ benchmark opens a temporary port on `127.0.0.1`,
calibrates a CPU workload at low traffic, and then sends real HTTP requests at
three rates. One worker serves requests in arrival order, with up to eight
waiting and HTTP 503 for excess arrivals.

InfraLab replays the observed arrival times with the median service time. The
table compares completed requests per second, rejection rate, p50, p95, and
peak queue size. It also shows the observed arrival rate and splits timing
into total response time, queue wait, and service time. Timing percentiles
cover completed requests. The measured values depend on the machine and build type.

Compare calibration with and without warm-up at the same rates (147, 279, and
440 requests per second):

```sh
./build/http-benchmark/infralab_benchmark 300 3 --fixed-rates
./build/http-benchmark/infralab_benchmark 300 3 --fixed-rates --warmup
```

With `--warmup`, the server handles 100 requests at 100 requests per second
before the 20-request calibration. The warm-up samples are discarded.

To check the queue with a fixed 3.4 ms service target on both sides, run:

```sh
./build/http-benchmark/infralab_benchmark 300 3 --fixed-rates --controlled
```

In controlled mode the HTTP worker holds its slot until the target duration
has elapsed. The reported HTTP service time includes any OS scheduling delay.
InfraLab uses exactly 3.4 ms. This mode skips CPU calibration.

### Server types, retries, and reports

- `compute` uses work units and processing speed. It is the default server type.
- `database` adds `access_time` in seconds.
- `network` adds transfer time using `bandwidth_bytes_per_second` and the
  request's optional `transfer_bytes`.
- Response p50/p95 cover completed operations and include any retry delay.

### Enable retries

```sh
./build/oop_main assets/custom/server_types/requests_retry.json --retry
./build/oop_main --compare assets/custom/server_types/servers_mixed.json \
  assets/custom/server_types/servers_upgraded.json assets/custom/server_types/requests_retry.json --retry
```

With `--retry`, a request with `"max_retries": 2, "retry_delay": 0.1` can
be attempted up to three times, with a 0.1-second delay after each rejection.
A retry is scheduled only when routing finds all eligible servers full.
Requests without a retry budget, or runs without the flag, reject immediately
when all servers are full. A retry pending at the simulation time limit counts
as unfinished. Reports count rejected attempts separately from permanently
rejected operations.

### Folosiți template-ul corespunzător grupei voastre!

| Laborant  | Link template                                |
|-----------|----------------------------------------------|
| Dragoș B  | https://github.com/Ionnier/oop-template      |
| Tiberiu M | https://github.com/MaximTiberiu/oop-template |
| Marius MC | https://github.com/mcmarius/oop-template     |

### Important!

Aveți voie cu agenți care generează cod doar dacă păstrați AGENTS.md și de `.internal/` *pe toată durata semestrului*.
Știm că se poate trișa foarte ușor. Ideea nu este să învățați să trișați mai bine, ci să înțelegeți ce faceți.
Codul generat pus "ca să fie"/pe care nu îl înțelegeți nu se punctează.

Codul din proiect trebuie să poată fi ușor de înțeles și de modificat de către altcineva. Pentru detalii, veniți la ore.

O cerință nu se consideră îndeplinită dacă este realizată doar prin cod generat.

- **Fără cod de umplutură/fără sens!**
- **Fără copy-paste!**
- **Fără variabile globale!**
- **Fără atribute publice!**
- **Fără date în cod!** Datele vor fi citite din fișier, rețea sau bază de date, aveți exemple destule.
- **Obligatoriu** fișiere cu date mai multe din care să citiți, obligatoriu cu biblioteci externe: fișiere (local sau server) sau baze de date
- obligatoriu (TBD) să integrați cel puțin două biblioteci externe pe lângă cele pentru stocare

**NOU!** Livrabile pentru toate temele:
- aplicație
- bibliotecă
- interfața publică pentru bibliotecă

### Tema 0

- [ ] Nume proiect (poate fi schimbat ulterior)
- [ ] Scurtă descriere a temei alese, ce v-ați propus să implementați

## Tema 1

#### Cerințe
- [x] definirea a minim **3-4 clase** folosind compunere cu clasele definite de voi; moștenirile nu se iau în considerare aici
- [x] constructori de inițializare cu parametri pentru fiecare clasă
- [x] pentru o aceeași (singură) clasă: constructor de copiere, `operator=` de copiere, destructor
<!-- - [ ] pentru o altă clasă: constructor de mutare, `operator=` de mutare, destructor -->
<!-- - [ ] pentru o altă clasă: toate cele 5 funcții membru speciale -->
- [x] `operator<<` pentru **toate** clasele pentru afișare (`std::ostream`) folosind compunere de apeluri cu `operator<<`
- [x] cât mai multe `const` (unde este cazul) și funcții `private`
- [x] implementarea a minim 3 funcții membru publice pentru funcționalități netriviale specifice temei alese, dintre care cel puțin 1-2 funcții mai complexe
  - nu doar citiri/afișări sau adăugat/șters elemente într-un/dintr-un vector
- [x] scenariu de utilizare **cu sens** a claselor definite:
  - crearea de obiecte și apelarea tuturor funcțiilor membru publice în main
  - vor fi adăugate în fișierul `tastatura.txt` DOAR exemple de date de intrare de la tastatură (dacă există) pentru a acoperi cât mai multe cazuri; dacă aveți nevoie de date din fișiere, creați alte fișiere separat
- [x] minim 52-60% din codul propriu să fie C++, adică să aveți mai mult cod decât ce e inclus în template; testele nu se pun, nu vă luați după procentajul din interfața web; detalii la ore
- [x] `.gitattributes` configurat corect (nu trebuie făcute modificări aici)
- [x] tag de `git`: de exemplu `v0.1`
- [x] serviciu de integrare continuă (CI) cu **toate bifele**; exemplu: GitHub Actions
- [x] code review #1 2 proiecte

Procentul C++ trebuie reverificat fără teste și cod extern.

## Tema 2

#### Cerințe
- [ ] separarea codului din clase în `.h` (sau `.hpp`) și `.cpp`
- [ ] moșteniri:
  - minim o clasă de bază și **3 clase derivate** din aceeași ierarhie; cele 3 derivate moștenesc aceeași clasă de bază
  - ierarhia trebuie să fie cu bază proprie, nu derivată dintr-o clasă predefinită
  - [ ] funcții virtuale (pure) apelate prin pointeri de bază din clasa care conține atributul de tip pointer de bază
    - minim o funcție virtuală va fi **specifică temei** (i.e. nu simple citiri/afișări sau preluate din biblioteci i.e. draw/update/render)
    - constructori virtuali (clone): sunt necesari, dar nu se consideră funcții specifice temei
    - afișare virtuală, interfață non-virtuală
  - [ ] apelarea constructorului din clasa de bază din constructori din derivate
  - [ ] clasă cu atribut de tip pointer la o clasă de bază cu derivate; aici apelați funcțiile virtuale prin pointer de bază, eventual prin interfața non-virtuală din bază
    - [ ] suprascris cc/op= pentru copieri/atribuiri corecte, copy and swap
    - [ ] `dynamic_cast`/`std::dynamic_pointer_cast` pentru downcast cu sens
    - [ ] smart pointers (recomandat, opțional)
- [ ] excepții
  - [ ] ierarhie proprie cu baza `std::exception` sau derivată din `std::exception`; minim **3** clase pentru erori specifice distincte
    - clasele de excepții trebuie să trateze categorii de erori distincte (exemplu de erori echivalente: citire fișiere cu diverse extensii)
  - [ ] utilizare cu sens: de exemplu, `throw` în constructor (sau funcție care întoarce un obiect), `try`/`catch` în `main`
  - această ierarhie va fi complet independentă de ierarhia cu funcții virtuale
- [ ] funcții și atribute `static`
- [ ] STL
- [ ] cât mai multe `const`
- [ ] funcții *de nivel înalt*, de eliminat cât mai mulți getters/setters/funcții low-level
- [ ] minim 75-78% din codul propriu să fie C++; testele nu se pun, nu vă luați după procentajul din interfața web
- [ ] la sfârșit: commit separat cu adăugarea unei noi clase derivate fără a modifica restul codului, **pe lângă cele 3 derivate deja adăugate** din aceeași ierarhie
  - noua derivată nu poate fi una existentă care a fost ștearsă și adăugată din nou
  - noua derivată va fi integrată în codul existent (adică va fi folosită, nu adăugată doar ca să fie)
- [ ] tag de `git` pe commit cu **toate bifele**: de exemplu `v0.2`
- [ ] code review #2 2 proiecte

## Tema 3

#### Cerințe
- [ ] 2 șabloane de proiectare (design patterns)
- [ ] o clasă șablon cu sens; minim **2 instanțieri**
  - [ ] preferabil și o funcție șablon (template) cu sens; minim 2 instanțieri
- [ ] minim 80-90% din codul propriu să fie C++; testele nu se pun, nu vă luați după procentajul din interfața web
<!-- - [ ] o specializare pe funcție/clasă șablon -->
- [ ] tag de `git` pe commit cu **toate bifele**: de exemplu `v0.3` sau `v1.0`
- [ ] code review #3 2 proiecte

## Instalare și diagnosticare

```sh
cmake --install build --config Debug --prefix install_dir
./install_dir/bin/oop_main
./scripts/run_valgrind.sh
```

Poți folosi și [scriptul CMake](scripts/cmake.sh). Pentru Ninja adaugă `-G Ninja`
la configurare. Pentru ASan folosește un build separat cu `-DUSE_ASAN=ON`
pe Linux, macOS sau Windows cu MSVC. Pentru Valgrind pe Windows folosește WSL.
Setează `RUN_INTERACTIVE=true` pentru intrare interactivă în Valgrind. Altfel,
scriptul citește din `tastatura.txt`.

Testele sunt obligatorii în CI. Testați logica din `src/` prin interfața din
`include/`, cu date independente de căi absolute și de intrarea interactivă.
Comportamentul serverului HTTP se poate verifica prin rularea benchmarkului.

## License

The project is licensed under [AGPLv3](LICENSE).

The [template repository](https://github.com/mcmarius/oop-template) itself is licensed under [Unlicense](LICENSE.template).

## Resurse


- Library name: JSON for Modern C++ / nlohmann/json
- Version: 3.12.0
- License: MIT
- Link: https://github.com/nlohmann/json
- Usage: parsing server and request configuration files.

- Library name: cpp-httplib
- Version: 0.69.0
- License: MIT
- Link: https://github.com/yhirose/cpp-httplib/tree/v0.69.0
- Usage: local HTTP server and client for the calibration benchmark.
- Vendored files: [header and license](ext/private/cpp-httplib).
