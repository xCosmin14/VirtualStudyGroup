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

- FTP pentru upload/download + notebook-uri (TCP)
- Mesaje și tot ce ține de tag-uri, notificări în chat (TCP)
- Status online și typing prin UDP
- Login/Register, schimbare info profil, căutare/adăugare prieteni (TCP)
- Auxiliare chaturi: căutare mesaje, taskuri, deadline-uri/alarme, poll-uri (TCP)



## Grupurile

- Nume, descriere, un admin
- Adăugare/eliminare membri
- Secțiune de fișiere
