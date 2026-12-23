# FjordOffice: dette gjenstår

Status 23. desember 2026: trinn 31 av 51 er laget. Redigering av presentasjoner er flyttet fram til trinn 30 og redigering av celler i regneark til trinn 31, så de andre Nextcloud-trinnene er nå 32–33 og det siste PDF-trinnet 34. Versjon 0.31 redigerer regneark: trykk på en celle, skriv en verdi eller en formel i cellelinjen nederst, velg funksjoner fra en liste, og trykk eller dra over celler for å sette dem inn i en formel. Nye regneark (xlsx, A4), lagring som xlsx, og kopier som ods, csv og PDF. Versjon 0.30 redigerer presentasjoner: tekst, nye, dupliserte, flyttede, skjulte og slettede lysbilder, oppsett, tekstbokser og tabeller, og nye presentasjoner. 0.29 lagrer dokumenter tilbake i Nextcloud og oppdager konflikter: en fil som er endret der i mellomtiden, overskrives aldri uten at du velger det, og uten nett venter endringene på telefonen. 0.28 logger inn på Nextcloud gjennom nettleseren (SSO) fra Innstillinger, og dokumenter der kan åpnes skrivebeskyttet. 0.27 fyller ut PDF-skjemaer og setter inn en tegnet signatur, og innholdslisten og lenkene virker også mens PDF-en redigeres. 0.26 kan sette merknader i PDF-er: utheving, penn, viskelær og tekstbokser. 0.25 har fanen Referanser med fotnoter, sluttnoter og innholdsfortegnelse, og lenker i tekstdokumenter kan følges. 0.24 har søk og erstatt og fanen Visning; nye dokumenter er A4 (0.23.1).
Detaljene om hvert trinn står i [ROADMAP.md](ROADMAP.md). Et trinn er ferdig først når det virker på telefonen.

## Må prøves på telefonen

- [ ] **Skriving (0.15):** norske og finske forslag blir riktige, uten doble ord. Dette avgjør om planen holder.
- [ ] **Skrivefart:** en bokstav vises på under 100 ms.
- [ ] **Lagring (0.16):** et Word-dokument kan lagres og åpnes igjen, også på en PC.
- [ ] **Gjenoppretting (0.16):** stoppes appen, tilbyr den det ulagrede arbeidet.
- [ ] **Filmeny (0.17):** kopi, PDF, deling, passord og nytt dokument.
- [ ] **Ribbon (0.20), bytte med tastaturet:** Ribbon kommer raskt i tastaturets plass og tilbake, uten at siden hopper.
- [ ] **Ribbon, halvskrevet ord:** ordet blir skrevet ferdig, ikke borte eller doblet, når en knapp trykkes.
- [ ] **Ribbon, fart:** knappene svarer med en gang, også i et langt dokument.
- [ ] **Ribbon, liggende:** den står ved siden av dokumentet, og stedet i dokumentet beholdes.
- [x] **Tabeller (0.21):** sette inn ved å dra over rutenettet, rader og kolonner, slå sammen og dele, stiler; lagret og åpnet i Word eller LibreOffice.
- [ ] **Faner og søk (0.21):** sveipe mellom fanene, og «Finn en funksjon» med tastaturet oppe.
- [ ] **Bilder fra galleriet (0.22, rettet i 0.24.1):** velgeren åpner og viser bildene i mappene, bildet kommer inn, og det er der etter lagring, også i Word eller LibreOffice.
- [ ] **Kamera (0.22, rettet i 0.24.1):** kameraet starter, søkeren står riktig vei (stående og liggende, bak og foran), bildet står riktig vei i dokumentet.
- [ ] **Flytte og endre størrelse (0.22):** dra i bildet og i hjørnet med fingeren, uten at siden ruller.
- [ ] **Lenker og symboler (0.22):** legge til, endre og fjerne en lenke, og sette inn et symbol.
- [ ] **Rapport med egen førsteside (0.23):** sideskift, topptekst fra side 2 med «Annerledes første side», sidetall nederst; lagret og åpnet i Word eller LibreOffice.
- [ ] **Oppsett (0.23):** størrelse, stående og liggende, marger, spalter og vannmerke; siden tegnes riktig etterpå.
- [ ] **A4 (0.23.1):** et nytt dokument er A4, også når det åpnes i Word eller LibreOffice.
- [ ] **Søk og erstatt (0.24):** søkelinjen øverst, med tastaturet oppe; treffet vises og rulles fram, opp og ned går gjennom treffene, og erstatt og «Alle» kan angres. Søk virker også når dokumentet bare leses.
- [ ] **Mobilvisning (0.24):** teksten passer skjermen og er lett å lese, stedet beholdes, skriving virker, og dokumentet har sine vanlige sider etter lagring. Også når telefonen snus.
- [ ] **Fotnoter og sluttnoter (0.25):** settes inn og skrives i med en gang, «Tilbake til teksten», nummereringen kan endres; lagret og åpnet i Word eller LibreOffice.
- [ ] **Innholdsfortegnelse (0.25):** settes inn, oppdateres etter en ny overskrift, og et trykk på en linje går til overskriften.
- [ ] **Lenker (0.25):** et trykk på en nettlenke ved lesing spør om den skal åpnes; «Åpne lenke» ved redigering.
- [ ] **Rediger PDF (0.26):** «Rediger» i nedtrekksmenyen åpner PDF-en på nytt på samme side, uten å vente lenge; også en lang PDF og en med passord.
- [ ] **Merknader (0.26):** merk tekst og uthev, understrek og stryk over i en farge; penn og viskelær med fingeren; tekstboks med tastaturet; slett og angre. Lagret og åpnet i en annen PDF-leser.
- [ ] **PDF-arbeid tas vare på (0.26):** stoppes appen, tilbys det ulagrede arbeidet i PDF-en igjen.
- [ ] **Skjema (0.27):** et ekte PDF-skjema (for eksempel fra NAV eller Skatteetaten): tekstfelt med tastaturet, avkrysning og radioknapper med trykk, nedtrekkslister åpner en liste. Påkrevde felt har rød ramme til de er fylt ut. Lagret og åpnet i en annen PDF-leser.
- [ ] **Signatur (0.27):** «Signatur» i fanen Merknader, tegn med fingeren, «Legg til». Signaturen kommer midt på skjermen, kan flyttes og gjøres større, og står der i en annen PDF-leser.
- [ ] **Nytt ODT-dokument (0.27.1):** «Nytt dokument», velg «OpenDocument-tekst (odt)», skriv og lagre. Filen er fortsatt .odt og åpnes i LibreOffice eller Collabora.
- [ ] **Nextcloud-innlogging (0.28):** Innstillinger i nedtrekksmenyen, «Logg inn», skriv adressen. Nettleseren åpner innloggingen (også med jobbkonto/SSO), og FjordOffice kommer fram av seg selv etterpå og viser navnet ditt.
- [ ] **Åpne fra Nextcloud (0.28):** «Åpne fra Nextcloud» viser mappene; et trykk på et dokument henter det (med fremdrift, kan avbrytes) og åpner det skrivebeskyttet, uten «Rediger». Filer FjordOffice ikke kan åpne er grå. «Lagre en kopi» legger det på telefonen.
- [ ] **Lagre tilbake (0.29):** åpne et tekstdokument fra Nextcloud, «Rediger», skriv og lagre. Overskriften sier «Lagret i Nextcloud», og endringen vises i Nextcloud i nettleseren. En fil du bare har lesetilgang til (delt skrivebeskyttet) åpnes uten «Rediger».
- [ ] **Konflikt (0.29):** åpne et dokument i FjordOffice, endre det samme dokumentet i Nextcloud i nettleseren, og lagre i FjordOffice. «Endret to steder» kommer; prøv «Behold begge» (en fil med «conflict» og klokkeslett i navnet dukker opp ved siden av), «Erstatt den i Nextcloud» og «Bruk den i Nextcloud». Ingenting skal overskrives uten at du har valgt det.
- [ ] **Uten nett (0.29):** flymodus, rediger og lagre et Nextcloud-dokument: «Ikke i Nextcloud ennå», og det står under «Ikke i Nextcloud ennå» på startsiden. Slå på nettet igjen: det lagres i Nextcloud av seg selv (innen noen minutter). Også etter at appen er lukket og åpnet igjen.
- [ ] **Nyere versjon (0.29):** åpne et dokument, endre det i nettleseren, åpne det igjen i FjordOffice uten å endre: «Hent den nyere versjonen» i nedtrekksmenyen.
- [ ] **.doc fra Nextcloud (0.29):** rediger og lagre en .doc: en .docx med samme navn kommer ved siden av i Nextcloud, og en melding sier navnet.
- [ ] **Redigere presentasjon (0.30):** åpne en pptx, «Rediger» i nedtrekksmenyen: lysbildene står under hverandre, og det er samme lysbilde som du så på. Trykk i en tittel, skriv med tastaturet (norske forslag), merk med håndtakene, gjør fet og farget. «Avslutt redigering» viser lysbildene ett om gangen igjen, på samme lysbilde.
- [ ] **Lysbilder (0.30):** fanen «Lysbilder» i båndet: nytt, dupliser, flytt opp og ned, skjul og slett. Det nye lysbildet kommer til syne. «Oppsett» viser bilder av oppsettene, og et trykk bytter oppsett. Kommandoene gjelder lysbildet du sist trykket på, eller det du har rullet fram til.
- [ ] **Tekstboks og tabell i lysbilde (0.30):** «Tekstboks» og «Tabell» i fanen «Sett inn»; trykk i en celle (litt inn fra kanten) for å skrive i den.
- [ ] **Lagre presentasjon (0.30):** lagre, åpne i LibreOffice Impress eller PowerPoint: teksten, lysbildene, de skjulte og oppsettene er som i FjordOffice. En .ppt lagres som .pptx ved siden av. «Lagre en kopi» som odp og PDF.
- [ ] **Ny presentasjon (0.30):** «Nytt dokument», velg «PowerPoint-presentasjon (pptx)»: den åpnes med redigering slått på.
- [ ] **Redigere regneark (0.31):** åpne en xlsx, «Rediger» i nedtrekksmenyen: cellelinjen kommer nederst. Trykk på en celle: den får ramme, og navnet og innholdet står i linjen. Skriv et tall og trykk Enter: det står i cellen, og cellen under er valgt. Hold en finger på en celle og dra: flere celler er valgt.
- [ ] **Formler (0.31):** skriv «=» og trykk på to celler, eller dra over flere: «=B3» eller «=B3:B7» kommer inn i formelen. «fx» viser funksjonene (de mest brukte først, og søk); en funksjon kommer inn som «SUM(». Resultatet regnes ut, og regnes ut på nytt når en celle endres.
- [ ] **Tastaturet i regneark (0.31):** cellelinjen står over tastaturet og ikke under det; cellen du skriver i, er i synet, også etter mange Enter nedover. Rammen følger cellene når arket rulles og zoomes, også med frosne rader og kolonner.
- [ ] **Angre og tømme i regneark (0.31):** knappene i cellelinjen angrer og tømmer de valgte cellene.
- [ ] **Lagre regneark (0.31):** lagre, åpne i LibreOffice Calc eller Excel: verdiene og formlene er der. En .xls lagres som .xlsx ved siden av, en .csv som csv. «Lagre en kopi» som ods, csv og PDF. Gjenoppretting etter at appen er stoppet.
- [ ] **Nytt regneark (0.31):** «Nytt dokument», velg «Excel-regneark (xlsx)»: det åpnes med redigering slått på.
- [ ] **Logge ut (0.28):** «Logg ut» i Innstillinger; app-passordet er borte under Personlige innstillinger → Sikkerhet i Nextcloud.
- [ ] **Lenker under redigering (0.27):** innholdslisten og lenker i en PDF virker også etter «Rediger».
- [ ] **Overskrifter og ordtelling (0.24):** innholdslisten viser overskriftene og går til dem; tallene stemmer med Word eller LibreOffice.
- [ ] **Tekstformat, avsnitt og lister (0.18–0.20):** knappene viser det som gjelder ved markøren, og alt kan angres.
- [ ] **Åpne fra andre apper (0.9):** fra filbehandleren, med appen lukket og åpen, og vedlegg fra e-post.
- [ ] **Tegnetid og minnebruk (0.7):** tallene under «Detaljer» i et langt dokument.

## Tekstdokumenter

- [x] 21 Tabeller: sette inn, rader, kolonner, slå sammen, dele, stiler. Fanene Sett inn og Tabell, og «Finn en funksjon»
- [x] 22 Bilder fra galleriet og kameraet: flytte og endre størrelse, bryting. Lenker og symboler
- [x] 23 Sideoppsett: størrelse, retning, marger, spalter, skift, topptekst, bunntekst, sidetall, vannmerke
- [x] 24 Søk og erstatt, navigasjon, ordtelling, mobilvisning
- [x] 25 Fotnoter, sluttnoter, innholdsfortegnelse, lenker

Etter trinn 25: sammenlign med Euro-Office på nytt.

## PDF

PDF-er åpnes i visningen som før; «Rediger» åpner dem på nytt i PDF-redigereren til sdkjs. Plan: [PDF-EDITING.md](PDF-EDITING.md).

- [x] 26 Merknader: utheve, understreke, gjennomstreke, penn, viskelær, tekstbokser, slette; lagre og gjenopprette
- [x] 27 Skjemaer og signatur: fylle ut felt, påkrevde felt merket, tegnet signatur; innholdsliste og lenker under redigering
- [ ] 34 Redigere tekst og bilder på sidene, legge til, slette og snu sider (etter Nextcloud)

## Nextcloud

Flyttet fram foran det siste PDF-trinnet. Innloggingen skjer i nettleseren (Login Flow v2), så SSO virker.

- [x] 28 Logge inn fra Innstillinger, bla i mapper, åpne dokumenter skrivebeskyttet
- [x] 29 Redigere og lagre tilbake, og oppdage konflikter
- [ ] 32 Opprette, laste opp, gi nytt navn, flytte, kopiere, slette; søke og sortere
- [ ] 33 Flere kontoer, og applås med PIN

## Regneark

- [x] 31 Redigere celler: verdier, formler, funksjonsliste, områder; nye regneark; kopier som ods og csv (flyttet fram i desember 2026)
- [ ] 35 Celleformat: tallformater, fyll, kantlinjer, justering
- [ ] 36 Rader og kolonner: sette inn, slette, skjule, slå sammen, fryse
- [ ] 37 Ark: legge til, flytte, skjule, sideoppsett

## Former og diagrammer

- [ ] 38 Former og tekstbokser
- [ ] 39 Fyll, omriss, skygge, farger
- [ ] 40 Diagrammer: sette inn, type, data
- [ ] 41 Diagramdetaljer og SmartArt

Etter trinn 41: sammenlign med Euro-Office på nytt.

## Presentasjoner

- [x] 30 Lysbilder: legge til, duplisere, flytte, skjule, slette, oppsett, tekst (flyttet fram i desember 2026)
- [ ] 42 Tema, bakgrunn, fargeoppsett, notater
- [ ] 43 Overganger og tid
- [ ] 44 Lysbildefremvisning og presentasjonsvisning

## Kommentarer og språk

- [ ] 45 Kommentarer: legge til, svare, løse, slette
- [ ] 46 Spore endringer: godta og avvise
- [ ] 47 Stavekontroll, også på norsk (Android-appen har dette nå)

## Samskriving

- [ ] 48 Bli med i en økt og se andres endringer
- [ ] 49 Redigere sammen: låser, markører, ny tilkobling

Krever en Nextcloud med Euro-Office og en dokumenttjener å teste mot.

## Ferdigstilling

- [ ] 50 Finpuss: skrifter, tilgjengelighet, fysisk tastatur, liggende visning, batteri
- [ ] 51 Versjon 1.0: sammenlign med Android, Harbour-sjekk, kildepakke

## Utenom trinnene

- [ ] Se gjennom og send patchen i `patches/` til Euro-Office
- [ ] Bestem om Noto-skriftene skal med (appen blir større)
- [x] Euro-Offices tomme mal for odt i «Nytt dokument» (0.27.1)
- [ ] Tomme maler for ods og odp i «Nytt dokument», når regneark og presentasjoner kan redigeres
- [ ] Bygg med Sailfish SDK 5.2.0.15 (nå brukes 5.1.0.11)
- [ ] Utskrift: finnes det en utskriftstjeneste for Sailfish-apper? Inntil videre: eksporter en PDF og del den

## Stoppunkter

| Etter trinn | Spørsmål |
|---|---|
| 15 | Er skrivingen god nok? Venter på test på telefonen |
| 32 | Gå videre til regneark, eller bli en ren tekstapp først? |
| 47 | Er samskriving realistisk med tjenerne folk bruker? |
