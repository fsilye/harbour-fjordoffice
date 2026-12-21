# FjordOffice: dette gjenstår

Status 21. desember 2026: trinn 19 av 50 er laget. Versjon 0.19.1 oppdaterer Euro-Offices kode.
Detaljene om hvert trinn står i [ROADMAP.md](ROADMAP.md). Et trinn er ferdig først når det virker på telefonen.

## Må prøves på telefonen

- [ ] **Skriving (0.15):** norske og finske forslag blir riktige, uten doble ord. Dette avgjør om planen holder.
- [ ] **Skrivefart:** en bokstav vises på under 100 ms.
- [ ] **Lagring (0.16):** et Word-dokument kan lagres og åpnes igjen, også på en PC.
- [ ] **Gjenoppretting (0.16):** stoppes appen, tilbyr den det ulagrede arbeidet.
- [ ] **Filmeny (0.17):** kopi, PDF, deling, passord og nytt dokument.
- [ ] **Tekstformat (0.18):** knappene viser formatet ved markøren.
- [ ] **Avsnitt og lister (0.19):** stiler, punktlister og lister med flere nivåer.
- [ ] **Åpne fra andre apper (0.9):** fra filbehandleren, med appen lukket og åpen, og vedlegg fra e-post.
- [ ] **Tegnetid og minnebruk (0.7):** tallene under «Detaljer» i et langt dokument.

## Tekstdokumenter

- [ ] 20 Tabeller: sette inn, rader, kolonner, slå sammen, dele, stiler
- [ ] 21 Bilder fra galleriet og kameraet: flytte og endre størrelse
- [ ] 22 Sideoppsett: størrelse, marger, skift, topptekst, bunntekst, sidetall
- [ ] 23 Søk og erstatt, navigasjon, ordtelling, mobilvisning
- [ ] 24 Fotnoter, sluttnoter, innholdsfortegnelse, lenker

Etter trinn 24: sammenlign med Euro-Office på nytt.

## Nextcloud

Kan flyttes fram hvis det haster mer.

- [ ] 25 Logge inn, bla i mapper, søke og sortere
- [ ] 26 Åpne, redigere og lagre tilbake, og oppdage konflikter
- [ ] 27 Opprette, laste opp, gi nytt navn, flytte, kopiere, slette
- [ ] 28 Flere kontoer, og applås med PIN

## Regneark

- [ ] 29 Redigere celler: verdier, formler, områder
- [ ] 30 Celleformat: tallformater, fyll, kantlinjer, justering
- [ ] 31 Rader og kolonner: sette inn, slette, skjule, slå sammen, fryse
- [ ] 32 Ark: legge til, flytte, skjule, sideoppsett, lagre som ods og csv

## Former og diagrammer

- [ ] 33 Former og tekstbokser
- [ ] 34 Fyll, omriss, skygge, farger
- [ ] 35 Diagrammer: sette inn, type, data
- [ ] 36 Diagramdetaljer og SmartArt

Etter trinn 36: sammenlign med Euro-Office på nytt.

## Presentasjoner

- [ ] 37 Lysbilder: legge til, duplisere, flytte, skjule, slette, tekst
- [ ] 38 Tema, bakgrunn, fargeoppsett, notater
- [ ] 39 Overganger og tid
- [ ] 40 Lysbildefremvisning og presentasjonsvisning

## PDF

- [ ] 41 Merknader: utheve, understreke, tegne, tekstbokser
- [ ] 42 Skjemaer og signatur
- [ ] 43 Redigere tekst og bilder, legge til, slette og snu sider

## Kommentarer og språk

- [ ] 44 Kommentarer: legge til, svare, løse, slette
- [ ] 45 Spore endringer: godta og avvise
- [ ] 46 Stavekontroll, også på norsk (Android-appen har dette nå)

## Samskriving

- [ ] 47 Bli med i en økt og se andres endringer
- [ ] 48 Redigere sammen: låser, markører, ny tilkobling

Krever en Nextcloud med Euro-Office og en dokumenttjener å teste mot.

## Ferdigstilling

- [ ] 49 Finpuss: skrifter, tilgjengelighet, fysisk tastatur, liggende visning, batteri
- [ ] 50 Versjon 1.0: sammenlign med Android, Harbour-sjekk, kildepakke

## Utenom trinnene

- [ ] Se gjennom og send patchen i `patches/` til Euro-Office
- [ ] Bestem om Noto-skriftene skal med (appen blir større)
- [ ] Ta i bruk Euro-Offices nye tomme maler for odt, ods og odp i «Nytt dokument»
- [ ] Bygg med Sailfish SDK 5.2.0.15 (nå brukes 5.1.0.11)
- [ ] Utskrift: finnes det en utskriftstjeneste for Sailfish-apper? Inntil videre: eksporter en PDF og del den

## Stoppunkter

| Etter trinn | Spørsmål |
|---|---|
| 15 | Er skrivingen god nok? Venter på test på telefonen |
| 28 | Gå videre til regneark, eller bli en ren tekstapp først? |
| 46 | Er samskriving realistisk med tjenerne folk bruker? |
