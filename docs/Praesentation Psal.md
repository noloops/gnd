
PSAL Design-Ziele
Minimalistischer, produkt-spezifischer Abstraction Layer
Statische Konfiguration wird aus dem PSAL ausgeschlossen
Enthält nur die Funktionalität, die im Produkt benötigt wird (YAGNI)

PSAL Vorschlag

Ist das SOLID?
SRP (Single Responsibility): Eine Klasse hat nur eine einzige Aufgabe
OCP (Open-Closed): Bestehender, Code wird nicht verändert, wenn neue Features dazukommen
LSP (Liskov Substitution): Not applicable
ISP (Interface Segregation): Kleine Interfaces
DIP (Dependency Inversion): Code sollte von Interfaces abhängen, nicht von Implementierungen

Ja, sauberes Link-Time-Interface!


Monostate Pattern
Klassen mit regulären Instanzmethoden, aber statischen Membern.
Anwendung: Wenn die Einzigartigkeit für den Client völlig transparent sein soll.
Steve Ball und John Crawford, 1996: Monostate Classes: The Power of One
Robert C. Martin, 2002: Agile Software Development: Principles, Patterns, and Practices




MISRA
Verbietet den Aufruf statischer Methoden über Objekte
Gleiche Absicht aber konsequenter
friends

MISRA Erlaubt ausdrücklich friends

