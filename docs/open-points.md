# gnd – Offene Punkte

Stand: erste Implementierungsskizze, Ziel MISRA C++:2023 mit Axivion als Referenz.

---

## 1. TypeId-Eindeutigkeit nicht gesichert

**Risiko:** Erhält ein zweiter Typ in `config/TypeIds.h` versehentlich eine bereits vergebene TypeId,
gibt es keinen Compile-Fehler und keinen Laufzeit-Assert – der falsche `handleMsg()`-Handler wird
aufgerufen.

**Aktuell:** Einmaligkeit ist ausschliesslich durch Review und Konvention gesichert (aufsteigende IDs,
alle an einem Ort).

**Lösung:** Generierte IDs eliminieren das Problem. Mögliche Varianten:

| Variante | Eigenschaft |
|---|---|
| FNV-1a-Hash des qualifizierten Typnamens (`constexpr`) | Stabil bei Umbenennung des Typs erst nach Neuberechnung; kollisionssicher für ≪ 2^8 registrierte Typen |
| Build-Script, das `TypeIds.h` aus einer zentralen Liste erzeugt | Stabile, prüfbare IDs; erfordert Build-Stufe |
| `__COUNTER__` per Makro (MSVC/GCC/Clang) | Nicht portabel, nicht MISRA |

Bis zur Umsetzung bleibt Review die einzige Absicherung.

---

## 2. `PLAN.md` enthält historischen Ist-Zustand

Abschnitt 2 («Analyse des Ist-Zustands») beschreibt Compile-Fehler und Designprobleme aus dem
Projektstadium vor Phase 0 – diese sind längst behoben. Ohne expliziten Hinweis sieht das für einen
neuen Leser nach aktuellem Zustand aus.

**Vorschlag:** Abschnitt 2 mit einem Klammervermerk versehen («Stand vor Phase 0 – behoben») oder
in ein eigenes Archiv-Dokument auslagern.

---

## 3. MISRA Deviation-Records formal unvollständig

DEV-001 und DEV-002 in `docs/misra-deviations.md` enthalten `*TODO*`-Felder:
Regel-ID, Kategorie (Required/Advisory), Axivion-Suppression-Syntax, «Genehmigt von», Datum.

Diese Felder können erst nach dem ersten Axivion-Lauf gefüllt werden. Bis dahin sind die Records
formell nicht abnehmbar im Sinne von MISRA Compliance:2020.

---

## 4. `m_p`-Namenspräfix nicht automatisch prüfbar

Die Namenskonvention für Zeiger-Member (`m_p`) lässt sich in clang-tidy nicht konfigurieren
(keine passende `readability-identifier-naming`-Option). Sie wird ausschliesslich durch Review
sichergestellt.

---

## 5. Watchdog fehlt

Es gibt noch keinen Watchdog (Phase 6 in `EXAMPLE1.md`). Wird er nur aus der Low-Prio-Hauptschleife getriggert,
bleibt ein hängender PendSV-Kontext (High-Prio) unsichtbar.

**Vorschlag (aus EXAMPLE1.md, Abschnitt 4.4):** Beide Kontexte setzen je ein Lebenszeichen;
`trigger()` wird nur aufgerufen, wenn beide sich gemeldet haben.

---

## 6. Status-Guard nur per Review

Jede Funktion mit `Status&` beginnt mit dem Guard `if (status.hasError()) { return; }` (siehe `Status.h`).
Ein fehlender Guard wird nur im Review gefunden. Mittelfristig: eigene Axivion-Regel.
