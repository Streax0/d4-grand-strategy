with open('src/companion/dashboard/index.html', 'r', encoding='utf-8') as f:
    text = f.read()

replacements = [
    ('<span class="brand-name">PARLIAMENT DIVISION &amp; COALITION DASHBOARD</span>',
     '<span class="brand-name">IZBA PARLAMENTARNA &amp; GŁOSOWANIA (Parliament Overhaul)</span>'),
    ('<span class="metric-label">Assembly</span>',
     '<span class="metric-label">Mandaty (Assembly)</span>'),
    ('<span class="metric-label">Majority Status</span>',
     '<span class="metric-label">Status Rządu (Majority)</span>'),
    ('<span class="metric-label">Coalition Stability</span>',
     '<span class="metric-label">Stabilność Koalicji</span>'),
    ('<span class="metric-label">Political Capital</span>',
     '<span class="metric-label">Kapitał Polityczny (PC)</span>'),
    ('&#9879; Legislative Division',
     '&#9879; Głosowanie nad Ustawami (Legislative Division)'),
    ('&#9889; Party Discipline &amp; Whips',
     '&#9889; Dyscyplina Klubowa / Whip (Party Whips)'),
    ('&#129309; Coalition Horse-Trading',
     '&#129309; Pakt Koalicyjny &amp; Negocjacje'),
    ('&#128218; Legislative Ledger',
     '&#128218; Dziennik Ustaw (History)'),
    ('<label class="form-label">Legislative Bill</label>',
     '<label class="form-label">Projekt Ustawy (Legislative Bill)</label>'),
    ('<label class="form-label">Required Majority Rule</label>',
     '<label class="form-label">Zasada Większości Głosów (Majority Rule)</label>'),
    ('Simple Majority (More FOR than AGAINST)',
     'Zwykła większość (> 50% głosów oddanych ZA)'),
    ('Absolute Majority (&gt; 50% of Total Seats)',
     'Bezwzględna większość (> 50% wszystkich posłów w izbie)'),
    ('Two-Thirds Supermajority (&ge; 66.7% Votes Cast)',
     'Większość kwalifikowana 2/3 (≥ 66.7% głosów)'),
    ('Three-Fifths Supermajority (&ge; 60.0% Votes Cast)',
     'Większość 3/5 (≥ 60.0% głosów)'),
    ('&#9879; Call Division (Vote)',
     '&#9879; PROWADŹ GŁOSOWANIE WIĘKSZOŚCIĄ (Call Division)'),
    ('&#128190; Sync to Savegame',
     '&#128190; Synchronizuj z Grą (Savegame)')
]

for src, dst in replacements:
    text = text.replace(src, dst)

with open('src/companion/dashboard/index.html', 'w', encoding='utf-8') as f:
    f.write(text)

print("Updated index.html successfully with Polish labels.")
