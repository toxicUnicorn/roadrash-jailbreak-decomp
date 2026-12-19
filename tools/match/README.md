# Matching tools / Інструменти для точного збігу

All 1717 game functions match since 2026-12-19, so there are no drafts left here: "all drafts" in the table means the
functions still under `#ifdef NON_MATCHING`, and the scripts that go over them now find nothing to do. They are kept as
a record of the method and for use in other projects.
Від 2026-12-19 збігаються всі 1717 функцій гри, тож чернеток більше немає: «усі чернетки» в таблиці — це функції під
`#ifdef NON_MATCHING`, і скриптам, що їх перебирають, тепер нема чого робити. Їх збережено як опис методу й для інших
проєктів.

Run from the repository root (WSL). Working data (bodies, score cache, index) stays in the untracked `local/dt/`.
Запускати з кореня репозиторію (WSL). Робочі дані (тіла функцій, кеш оцінок, індекс) лишаються в `local/dt/` поза git.

| Step | Command | EN | UK |
|---|---|---|---|
| 1 | `rank.py` | scores all drafts | оцінює всі чернетки |
| 2 | `why.py FUNC` | likely cause of each difference | імовірна причина кожної розбіжності |
| 3 | `df.py BODY` | side-by-side diff; `T` marks a branch to another place | порівняння поруч; `T` — перехід веде в інше місце |
| 4 | `frag.py build`, `frag.py FUNC` | the same asm fragment in matched functions, with its C | той самий фрагмент у готових функціях разом із C |
| 5 | `m2ctry.py FUNC` | m2c body: structure for far drafts | тіло від m2c: структура для далеких чернеток |
| 6 | `gm.sh GENERATOR FUNC` | scores generated variants | оцінює згенеровані варіанти |
| 7 | `prio.py BODY`, `confl.sh` | register allocation order and conflicts | порядок розподілу регістрів і конфлікти |
| 8 | `beam.py SRC FUNC SEC SEED`, `round.sh` | search over natural mutations | пошук за природними мутаціями |
| 9 | `mergescan.py`, `volscan.py`, `stscan.py` | one idea over all drafts | одна ідея на всіх чернетках |
| 10 | `refscan.py`, `parscan.py`, `tmpscan.py`, `webs.py` | structure is right, registers are not: reference counts, parameter copies, temporaries, splitting and merging variables | структура правильна, регістри ні: кількість звертань, копії параметрів, тимчасові, поділ і злиття змінних |
| 11 | `aliasscan.py`, `barrier.py`, `bitscan.py` | schedule: aliasing of globals; hidden do { } while (0) or loop borders; masks that are really bit fields | планування: псевдоніми глобальних; приховані do { } while (0) чи межі циклів; маски, що насправді є бітовими полями |
| 12 | `lesson.py` | transformations that already gave matches, over all drafts | перетворення, що вже давали збіг, на всіх чернетках |
| 13 | `ks.py VARIANTS FUNC` | ranks variants by structure only | упорядковує варіанти лише за структурою |
| 13 | `kw.py VARIANTS FUNC FROM TO` | compares variants only in one window of the function | порівнює варіанти лише в одному вікні функції |
| 13 | `blk.py GENERATOR FUNC [KEY...]` | scores variants block by block, keeps good local changes even when the whole score is worse, suggests options to combine | оцінює варіанти поблоково, не губить вдалих локальних змін, коли загальна оцінка гірша, підказує, що поєднати |
| 13 | `sharescan.py DRAFT SRC FUNC [2]` | one register off: scores the draft with every pair (or two pairs) of local `s32`/`u32` variables made one; inline small helpers by hand first | збігається все, крім регістра: оцінює чернетку, де кожна пара (або дві пари) локальних `s32`/`u32` — одна змінна; дрібні inline спершу розгорнути вручну |
| 13 | `varmerge.py BODY FUNC OUT [ROUNDS]` | greedily merges pairs of local variables (registers shared by unrelated values); check every merge by hand | жадібно зливає пари локальних змінних (спільний регістр для різних значень); кожне злиття перевіряти вручну |
| 14 | `bytes.py` | built images against the disc, word by word, after landing | зібрані файли проти диска, слово за словом, після вставлення |
| 13 | `wrapscan.py OUT MAXROWS ROUNDS [FUNC...]` | finds statements that stood in a do { } while (0) macro (their registers weigh more) | шукає оператори, що стояли в макросі do { } while (0) (їхні регістри важать більше) |
| 13 | `queue_run.py MINUTES [JOBS] [FUNC...]` | short time slots over every draft, switches the method when it stops helping; writes only to `local/dt/queue` | короткі раунди всіма чернетками, змінює метод, коли той перестає допомагати; пише лише в `local/dt/queue` |
| 14 | `rtl.py BODY OUTDIR` | dumps every GCC pass | дамп усіх проходів GCC |
| 15 | `ins.sh`, `save.sh` | insert a match / store a draft | вставити збіг / зберегти чернетку |

A score of 0 is only a candidate: read the body (no equal arms, no empty code), then `make` must print 4×OK.
Оцінка 0 — лише кандидат: треба прочитати тіло (без однакових гілок і порожнього коду), а `make` має дати 4×OK.

`gcc-fast/build.sh` builds a faster cc1 with identical output for the search; without it the project cc1 is used.
`gcc-fast/build.sh` збирає швидший cc1 з ідентичним виводом для пошуку; без нього береться cc1 проєкту.
