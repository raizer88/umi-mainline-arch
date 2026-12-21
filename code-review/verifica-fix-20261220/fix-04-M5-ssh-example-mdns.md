# Fix 04-M5 (F9) — alias SSH senza dipendenza da mDNS non fornito

## Modifica fatta

In `deploy/ssh-config.example` ho sostituito `HostName umi.local` con il placeholder esplicito `HostName <IP-DI-UMI>` in entrambi gli alias WiFi (`umi` e `umi-user`). Il commento sopra i blocchi dice di usare l'IP LAN attuale di umi (cita `192.168.1.250` come valore al momento della scrittura) o di riservare quell'indirizzo nel DHCP del router; in alternativa descrive l'installazione di `avahi` + `nss-mdns` sul device e di un resolver mDNS sul PC, precisando che il repo non fornisce né configura nulla di tutto questo. `umi-usb` e `umi-user-usb` restano su `192.168.42.1`.

In `deploy/README.md` la sezione SSH ora indica di appendere l'example a `C:\Users\panza\.ssh\config` e di sostituire `<IP-DI-UMI>` con l'IP LAN corrente (o con una prenotazione DHCP), poi gli esempi di test sono `ssh umi` e `ssh umi-user` al posto del vecchio `root@192.168.1.253`/`umi@192.168.1.253`. Ho tolto la ripetizione dell'istruzione di append dal paragrafo successivo e aggiunto la stessa alternativa mDNS contemplata dall'example.

## File:righe toccati

- `deploy/ssh-config.example:4-8` — commento su placeholder, DHCP reservation e mDNS.
- `deploy/ssh-config.example:11` e `:27` — `HostName <IP-DI-UMI>` per `umi` e `umi-user`.
- `deploy/README.md:116-131` — istruzioni, esempi `ssh umi`/`ssh umi-user` e nota mDNS. Le altre modifiche già presenti in `deploy/README.md` sono state lasciate intatte.

## Controlli eseguiti

- `git diff --check -- deploy/ssh-config.example deploy/README.md` — nessun errore di whitespace.
- Riletto il diff completo dei due file e i file finali con i numeri di riga.
- Ricerca su `deploy/ssh-config.example` e `deploy/README.md`: nessuna occorrenza di `umi.local` né di `192.168.1.253`.
- Nessuna build, nessuno script eseguito; non ho provato `ssh` contro il device.

## Dubbi

- `192.168.1.250` è indicato nel commento come esempio al momento della scrittura, non l'ho verificato dal vivo; il valore attivo resta il placeholder, che va sostituito (o coperto da una prenotazione DHCP).
- Il placeholder con parentesi angolari è volutamente non utilizzabile così com'è: senza la sostituzione `ssh umi` fallisce, ma il messaggio lo rende esplicito. La procedura mDNS è solo documentata, non installata né collaudata.
