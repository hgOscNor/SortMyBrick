# SortMyBrick

## Lego-sortering med datorseende (CV)

Ett projekt för att automatiskt sortera LEGO-bitar med hjälp av bildanalys (computer vision) och en manipulator.

## Medlemmar

- Oscar
- Keylan
- Robin
- Aidin

## Utvekling

### Kamera

Installera appen [IP Webcam](https://play.google.com/store/apps/details?id=com.pas.webcam&hl=sv&pli=1) på en Android-telefon. Starta appen och välj "Start server". Notera IP-adressen som visas, t.ex. `http://

## Projectplan

### Delmål

1. Separera enskild bit
2. Skanna bit (identifiera med CV)
3. Flytta biten (placera i rätt magasin)
4. Starta om / återställ för nästa cykel

### Arbetsplan fram till v.50

- v.36–v.38
  - Bestäm hårdvara (kamera, belysning, sorteringsyta, manipulator)
  - Sätt upp utvecklingsmiljö och versionshantering
  - Sätta upp kamerastream till pythonserver

- v.39–v.41
  - Testa [brickognize](https://brickognize.com/)
  - Skissa på hårdvara, esp, rullband, hållare m.m.

- v.42–v.44
  - Påbörja utveckling av mekanism för att separera enskilda bitar
  - Fixa annan hårdvara som behövs (rullband, hållare, belysning)

- v.45–v.47
  - Första test av hela systemet
  - Hitta lösa problem

- v.48–v.49
  - Integrera alla komponenter
  - Finslipa

- v.50: Demo och dokumentation
  - Förbered en demo för presentation
  - Sammanställ dokumentation, instruktionsmanual och framtida förbättringsförslag
  - Leverans: demo och README/konfigurationsguide

### Flödesschema

- Öppna [filen](https://drive.google.com/file/d/1OC3C6sR18h6_vbTAWDYjcz25fHn8egxI/view?usp=sharing) i [draw.io](https://app.diagrams.net/) för att redigera.

## Firebase-kommunikation

Servern använder Firebase Realtime Database för att kommunicera med sorteringssystemet.

### Data som skickas

| Sökväg | Typ | Beskrivning |
|---|---|---|
| `bucket_index` | Integer | Indexet för hinken som tilldelats den detekterade LEGO-biten. Index börjar på `0`. |
| `new_detection` | Boolean | Sätts till `true` när en ny detektion har skickats. |
| `ready_for_next` | Boolean | Sätts till `false` innan en detektion skickas. Servern väntar sedan tills värdet ändras till `true`. |
| `detections/skipping` | Boolean | `true` när detektionen hoppas över, exempelvis när flera olika LEGO-typer identifieras. Annars `false`. |

### Flöde för en detektion

1. Servern identifierar en LEGO-bit.
2. Biten tilldelas ett hinkindex via `bucket_index`.
3. `new_detection` sätts till `true`.
4. Det externa sorteringssystemet behandlar detektionen.
5. Sorteringssystemet sätter `ready_for_next` till `false`.
6. Servern väntar tills `ready_for_next` blir `true`
7. Servern skickar därefter nästa detektion.

De första åtta unika LEGO-typerna tilldelas hinkindex `0`–`7`. Om fler än åtta typer upptäcks genereras ett fel.
