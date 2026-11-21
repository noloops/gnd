
Framework für Bare-Metal-Firmware

Design Ziele
Clean Code vs MISRA
Runtime
Messaging
Asserts



Design Ziele
Geringer Aufwand für Implementierung und Wartung
Kein Designer-Tool
Keine aufwändige Code-Generatoren
MISRA C++:2023-Konform
Clean Code
Einfache Nutzung

Clean Code vs MISRA
Viele Clean Code Prinzipien wie YAGNI KISS DRY FCoI SLAP sind im Einklang mit MISRA.
Das D für Dependency-Inversion in SOLID steht aber im Krassen Widerspruch zu MISRA:
Dependency Inversion verhindert eine verlässliche statische Codeanalyse zur Kompilierzeit und gefährdet damit die deterministische Vorhersagbarkeit in sicherheitskritischen Systemen.

Vorschlag: Konsequente Vermeidung von Dependency-Inversion, das Testing-Konzept muss sich dieser Vorgabe anpassen. 

Vorschlag: Handler Mode Scheduler
Als sehr einfache Lösung kann neben einem Handler Mode Scheduler ein Handler Mode Scheduler für high-prio Tasks implementiert werden.
Dies ist u.a. im Einklang ist mit AUTOSAR OS Scalability Class 1 (SC1):
Category 2 ISR with Cooperative Task Execution

Handler Mode Scheduler-Umsetzung:
...


Vorschlag Messaging
Remoting ist out-of-scope, resp. separiert
Normale structs können verwendet werden, mit compile-time-checks beim senden:
is_trivially_copyable
is_standard_layout
std::array ist somit erlaubt, wenn der Element-Typ diese Bedingungen erfüllt

Vorschlag Routing
Module werden über ein Enum identifiziert
Jedes Modul kann jedem Modul Nachrichten schicken
Die send-Methode verwendet den Enum als Template-Parameter 
Compile-Time-Error wenn das Modul die Message nicht unterstützt
Routing und die Priorisierung der Messages werden von Hand geschrieben

Vorschlag Module
Modul-Klassen werden von Hand geschrieben
Modul-Klassen müssen keine Interfaces implementieren
Eine gemeinsame Basis-Klasse für Module ist Sache der Applikation
Für das Dispatching ist das Framework zuständig
Dazu werde Templates und generierter Code eingesetzt, aber minimalistisch.

Bild

Umsetzung im Code

MISRA-konformes Assert-Design
- **Deterministischer Kontrollfluss:** Keine registrierbaren oder kaskadierbaren Handler erlaubt.
- **Strikte Zweckbindung:** Ausschliesslich für Design- und Logikfehler (kein reguläres Fehlermanagement).
- **Garantiertes Terminieren:** Nachfolgender Code darf niemals ausgeführt werden (noreturn).
- **Permanente Absicherung:** Kein Herausschneiden im Release-Build (Code-Identität zwischen Test und Feld).

Ein trivialer Assert-Handler mit Link-Time-Polymorphie ist MISRA-konform.



Korr:
wir ein Template

Vorschlag: Routing screenshot Dispatcher...
Vorschlag: Module implementieren handleMsg-methode für jeden Message-Typ (Convention over Configuration)