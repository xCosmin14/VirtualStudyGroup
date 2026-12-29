# **Virtual Study Group**

## **Features**

- Transfer de fișiere \- preview doar pentru imagini. Fișiere descărcabile din client (iconițe pentru tipurile relevante + fallback)
- Direct Messaging 
- Teme predefinite per-chat  
- Notebook-uri custom cu noțiuni editabile 1 user at a time  
- Nicknames  
- Taskuri, deadline-uri/alarme , precizări/note per-chat  
- Notificări pe grupuri cât timp userul e în aplicație, se poate da mute  
- Canale ca pe Discord  
- Suport markdown  
- Polls  
- Căutare mesaje, pinned messages
- Tag-uri pe useri sau everyone
- Log-uri de server



## Componente server (fișiere)

**Trei procese separate, după profilul de trafic:** `api_server` (request/response), `realtime_server` (conexiuni lungi, mesaje mici) și `file_server` (transferuri lungi). Un upload mare nu poate îngheța chatul, iar un crash rămâne izolat.

**Storage partajat:** o singură bază SQLite (WAL + FTS5), accesată de toate cele trei procese.

**Bus intern:** `realtime_server` expune un socket intern (Unix domain sau TCP pe 127.0.0.1) cu comenzi de tip `EVENT <channel_id> <tip> <payload>`. `api_server` și `file_server` îl folosesc ca să declanșeze livrări live.

- ### api_server - TCP - 2/3 pthread workers 

  ​	Login + register + info cont + prieteni + căutare mesaje + deadlines + alarme + polls

- ### realtime_server - 2 epoll workers

  - **Thread epoll:** TCP pentru mesaje, taguri și notificări. UDP doar pentru typing, ca best-effort.
  - **Thread writer (persistență):** primește mesajele printr-o coadă și le scrie în batch-uri, într-o singură tranzacție. Thread-ul epoll nu face I/O pe disc, nici pentru log-uri (scrie în buffer).

- ### file_server - tcp - 2 pthread workers

  ​	Tot ce ține de fișiere + notebooks



## Grupurile

- Nume, descriere, un admin
- Adăugare/eliminare membri
- Secțiune de fișiere
