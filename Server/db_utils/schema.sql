-- =====================================================================
-- Virtual Study Group
-- =====================================================================

PRAGMA journal_mode = WAL;      
PRAGMA foreign_keys = ON;       
PRAGMA temp_store = MEMORY;
PRAGMA cache_size = -16000;
PRAGMA wal_autocheckpoint = 1000;

BEGIN;


CREATE TABLE Users (
    uid            INTEGER PRIMARY KEY AUTOINCREMENT,
    username       TEXT    NOT NULL UNIQUE COLLATE NOCASE CHECK (length(username) BETWEEN 3 AND 32),
    display_name   TEXT    NOT NULL CHECK (length(display_name) BETWEEN 1 AND 64),
    password_hash  TEXT    NOT NULL CHECK (length(password_hash) BETWEEN 8 AND 32),   
    photo_path     TEXT    CHECK (photo_path IS NULL OR length(photo_path) <= 256),    
    created_at     INTEGER NOT NULL DEFAULT (CAST(strftime('%s','now') AS INTEGER))
) STRICT;

CREATE TABLE Sessions (
    token       TEXT    PRIMARY KEY CHECK (length(token) = 32),
    uid         INTEGER NOT NULL REFERENCES Users(uid) ON DELETE CASCADE,
    created_at  INTEGER NOT NULL DEFAULT (CAST(strftime('%s','now') AS INTEGER)),
    expires_at  INTEGER NOT NULL DEFAULT (CAST(strftime('%s','now','+30 days') AS INTEGER)),
    CHECK (expires_at > created_at)
) STRICT, WITHOUT ROWID;

CREATE INDEX idx_sessions_uid     ON Sessions(uid);
CREATE INDEX idx_sessions_expires ON Sessions(expires_at);

-- ---------------------------------------------------------------------
-- Prietenii
-- ---------------------------------------------------------------------
CREATE TABLE Friend_Requests (
    request_id  INTEGER PRIMARY KEY AUTOINCREMENT,
    sender_uid  INTEGER NOT NULL REFERENCES Users(uid) ON DELETE CASCADE,
    target_uid  INTEGER NOT NULL REFERENCES Users(uid) ON DELETE CASCADE,
    created_at  INTEGER NOT NULL DEFAULT (CAST(strftime('%s','now') AS INTEGER)),
    CHECK (sender_uid != target_uid)
) STRICT;

CREATE UNIQUE INDEX idx_friend_requests_pair   ON Friend_Requests(MIN(sender_uid, target_uid), MAX(sender_uid, target_uid));
CREATE INDEX        idx_friend_requests_target ON Friend_Requests(target_uid);     

CREATE TABLE Friendships (
    uid_1       INTEGER NOT NULL REFERENCES Users(uid) ON DELETE CASCADE,
    uid_2       INTEGER NOT NULL REFERENCES Users(uid) ON DELETE CASCADE,
    created_at  INTEGER NOT NULL DEFAULT (CAST(strftime('%s','now') AS INTEGER)),
    PRIMARY KEY (uid_1, uid_2),
    CHECK (uid_1 < uid_2)                                                 
) STRICT, WITHOUT ROWID;

CREATE INDEX idx_friendships_uid2 ON Friendships(uid_2);               

-- ---------------------------------------------------------------------
-- Grupuri si membri
-- ---------------------------------------------------------------------
CREATE TABLE Study_Groups (
    group_id     INTEGER PRIMARY KEY AUTOINCREMENT,
    name         TEXT    NOT NULL CHECK (length(name) BETWEEN 1 AND 64),
    description  TEXT    NOT NULL DEFAULT '' CHECK (length(description) <= 256),
    photo_path   TEXT    CHECK (photo_path IS NULL OR length(photo_path) <= 256),
    created_by   INTEGER NOT NULL REFERENCES Users(uid) ON DELETE RESTRICT,   -- era DATETIME in schema veche
    created_at   INTEGER NOT NULL DEFAULT (CAST(strftime('%s','now') AS INTEGER))
) STRICT;

CREATE INDEX idx_groups_created_by ON Study_Groups(created_by);

CREATE TABLE Memberships (
    uid        INTEGER NOT NULL REFERENCES Users(uid)               ON DELETE CASCADE,
    group_id   INTEGER NOT NULL REFERENCES Study_Groups(group_id)   ON DELETE CASCADE,
    is_admin   INTEGER NOT NULL DEFAULT 0 CHECK (is_admin IN (0, 1)),
    joined_at  INTEGER NOT NULL DEFAULT (CAST(strftime('%s','now') AS INTEGER)),
    PRIMARY KEY (uid, group_id)
) STRICT, WITHOUT ROWID;

CREATE INDEX        idx_memberships_group     ON Memberships(group_id);
CREATE UNIQUE INDEX idx_memberships_one_admin ON Memberships(group_id) WHERE is_admin = 1;   -- cerinta: un singur admin per grup

-- ---------------------------------------------------------------------
-- Fisiere
-- ---------------------------------------------------------------------
CREATE TABLE Files (
    file_id       INTEGER PRIMARY KEY AUTOINCREMENT,
    group_id      INTEGER NOT NULL REFERENCES Study_Groups(group_id) ON DELETE CASCADE,
    uploader_uid  INTEGER NOT NULL REFERENCES Users(uid)             ON DELETE CASCADE,
    file_name     TEXT    NOT NULL CHECK (length(file_name) BETWEEN 1 AND 128),
    extension     TEXT    NOT NULL DEFAULT '' CHECK (length(extension) <= 16),
    file_size     INTEGER NOT NULL CHECK (file_size > 0),
    storage_path  TEXT    NOT NULL UNIQUE CHECK (length(storage_path) <= 256),     -- ex. files/<group>/<uuid>
    uploaded_at   INTEGER NOT NULL DEFAULT (CAST(strftime('%s','now') AS INTEGER))
) STRICT;

CREATE INDEX idx_files_group    ON Files(group_id);
CREATE INDEX idx_files_uploader ON Files(uploader_uid);

-- ---------------------------------------------------------------------
-- Mesaje
-- ---------------------------------------------------------------------
CREATE TABLE Messages (
    message_id   INTEGER PRIMARY KEY AUTOINCREMENT,
    group_id     INTEGER NOT NULL REFERENCES Study_Groups(group_id) ON DELETE CASCADE,
    sender_uid   INTEGER NOT NULL REFERENCES Users(uid)             ON DELETE CASCADE,
    reply_to_id  INTEGER REFERENCES Messages(message_id)            ON DELETE SET NULL,
    file_id      INTEGER REFERENCES Files(file_id)                  ON DELETE CASCADE,
    content      TEXT    NOT NULL DEFAULT '' CHECK (length(content) <= 2048),
    is_pinned    INTEGER NOT NULL DEFAULT 0 CHECK (is_pinned IN (0, 1)),
    sent_at      INTEGER NOT NULL DEFAULT (CAST(strftime('%s','now') AS INTEGER)),
    CHECK (content <> '' OR file_id IS NOT NULL)                        
) STRICT;

CREATE INDEX idx_messages_group_id ON Messages(group_id, message_id DESC);              
CREATE INDEX idx_messages_pinned   ON Messages(group_id, message_id DESC) WHERE is_pinned = 1;

CREATE INDEX idx_messages_sender   ON Messages(sender_uid);
CREATE INDEX idx_messages_reply    ON Messages(reply_to_id) WHERE reply_to_id IS NOT NULL;
CREATE INDEX idx_messages_file     ON Messages(file_id)     WHERE file_id IS NOT NULL;


CREATE VIRTUAL TABLE Messages_fts USING fts5(
    content, group_id UNINDEXED,
    content = 'Messages', content_rowid = 'message_id',
    tokenize = 'unicode61 remove_diacritics 2'                              
);

CREATE TRIGGER trg_messages_fts_ai AFTER INSERT ON Messages BEGIN
    INSERT INTO Messages_fts(rowid, content, group_id) VALUES (new.message_id, new.content, new.group_id);
END;
CREATE TRIGGER trg_messages_fts_ad AFTER DELETE ON Messages BEGIN
    INSERT INTO Messages_fts(Messages_fts, rowid, content, group_id) VALUES ('delete', old.message_id, old.content, old.group_id);
END;
CREATE TRIGGER trg_messages_fts_au AFTER UPDATE OF content ON Messages BEGIN
    INSERT INTO Messages_fts(Messages_fts, rowid, content, group_id) VALUES ('delete', old.message_id, old.content, old.group_id);
    INSERT INTO Messages_fts(rowid, content, group_id) VALUES (new.message_id, new.content, new.group_id);
END;

CREATE TRIGGER trg_messages_integrity BEFORE INSERT ON Messages BEGIN
    SELECT RAISE(ABORT, 'sender is not a member of the group')
    WHERE NOT EXISTS (SELECT 1 FROM Memberships WHERE uid = NEW.sender_uid AND group_id = NEW.group_id);

    SELECT RAISE(ABORT, 'reply target belongs to another group')
    WHERE NEW.reply_to_id IS NOT NULL
      AND NOT EXISTS (SELECT 1 FROM Messages WHERE message_id = NEW.reply_to_id AND group_id = NEW.group_id);

    SELECT RAISE(ABORT, 'file belongs to another group')
    WHERE NEW.file_id IS NOT NULL
      AND NOT EXISTS (SELECT 1 FROM Files WHERE file_id = NEW.file_id AND group_id = NEW.group_id);
END;


CREATE TABLE Notebooks (
    notebook_id      INTEGER PRIMARY KEY AUTOINCREMENT,
    group_id         INTEGER NOT NULL REFERENCES Study_Groups(group_id) ON DELETE CASCADE,
    created_by       INTEGER NOT NULL REFERENCES Users(uid)             ON DELETE CASCADE,
    name             TEXT    NOT NULL CHECK (length(name) BETWEEN 1 AND 128),
    subject          TEXT    NOT NULL DEFAULT '' CHECK (length(subject) <= 64),
    updated_at       INTEGER NOT NULL DEFAULT (CAST(strftime('%s','now') AS INTEGER)),
    version          INTEGER NOT NULL DEFAULT 1,          
    locked_by        INTEGER REFERENCES Users(uid) ON DELETE SET NULL, 
    lock_expires_at  INTEGER                         
) STRICT;

CREATE INDEX idx_notebooks_group   ON Notebooks(group_id);
CREATE INDEX idx_notebooks_creator ON Notebooks(created_by);
CREATE INDEX idx_notebooks_locker  ON Notebooks(locked_by) WHERE locked_by IS NOT NULL;

CREATE TABLE Notebook_Content (
    notebook_id  INTEGER PRIMARY KEY REFERENCES Notebooks(notebook_id) ON DELETE CASCADE,
    content      TEXT    NOT NULL DEFAULT '' CHECK (length(CAST(content AS BLOB)) <= 3145728) 
) STRICT;

CREATE TRIGGER trg_notebooks_content_row AFTER INSERT ON Notebooks BEGIN
    INSERT INTO Notebook_Content(notebook_id) VALUES (new.notebook_id);   
END;


CREATE TABLE Tasks (
    task_id      INTEGER PRIMARY KEY AUTOINCREMENT,
    group_id     INTEGER NOT NULL REFERENCES Study_Groups(group_id) ON DELETE CASCADE,
    created_by   INTEGER NOT NULL REFERENCES Users(uid)             ON DELETE CASCADE,
    assigned_to  INTEGER REFERENCES Users(uid)                      ON DELETE SET NULL,
    title        TEXT    NOT NULL CHECK (length(title) BETWEEN 1 AND 128),
    description  TEXT    NOT NULL DEFAULT '' CHECK (length(description) <= 512),
    start_at     INTEGER NOT NULL DEFAULT (CAST(strftime('%s','now') AS INTEGER)),
    deadline_at  INTEGER,                                       -- NULL = fara deadline (nu 0)
    completed    INTEGER NOT NULL DEFAULT 0 CHECK (completed IN (0, 1)),
    CHECK (deadline_at IS NULL OR deadline_at >= start_at)
) STRICT;

CREATE INDEX idx_tasks_group    ON Tasks(group_id, completed, deadline_at);
CREATE INDEX idx_tasks_creator  ON Tasks(created_by);
CREATE INDEX idx_tasks_assigned ON Tasks(assigned_to) WHERE assigned_to IS NOT NULL;

CREATE TRIGGER trg_tasks_assignee_ins BEFORE INSERT ON Tasks WHEN NEW.assigned_to IS NOT NULL BEGIN
    SELECT RAISE(ABORT, 'assignee is not a member of the group')
    WHERE NOT EXISTS (SELECT 1 FROM Memberships WHERE uid = NEW.assigned_to AND group_id = NEW.group_id);
END;
CREATE TRIGGER trg_tasks_assignee_upd BEFORE UPDATE OF assigned_to, group_id ON Tasks WHEN NEW.assigned_to IS NOT NULL BEGIN
    SELECT RAISE(ABORT, 'assignee is not a member of the group')
    WHERE NOT EXISTS (SELECT 1 FROM Memberships WHERE uid = NEW.assigned_to AND group_id = NEW.group_id);
END;
-- cand cineva paraseste grupul, taskurile lui devin neasignate
CREATE TRIGGER trg_memberships_leave AFTER DELETE ON Memberships BEGIN
    UPDATE Tasks SET assigned_to = NULL WHERE group_id = old.group_id AND assigned_to = old.uid;
END;

-- ---------------------------------------------------------------------
-- Notificari
-- ---------------------------------------------------------------------
CREATE TABLE Notifications (
    notification_id INTEGER PRIMARY KEY AUTOINCREMENT,
    uid         INTEGER NOT NULL REFERENCES Users(uid) ON DELETE CASCADE,   -- cine o primeste
    actor_uid   INTEGER NOT NULL REFERENCES Users(uid) ON DELETE CASCADE,   -- cine a provocat-o = Target-UID
    type        INTEGER NOT NULL,                                           -- NotificationType din queries.h
    request_id  INTEGER REFERENCES Friend_Requests(request_id) ON DELETE CASCADE,
    group_id    INTEGER REFERENCES Study_Groups(group_id)      ON DELETE CASCADE,
    details     TEXT    NOT NULL DEFAULT '',                                -- titlul taskului, numele fisierului
    created_at  INTEGER NOT NULL DEFAULT (CAST(strftime('%s','now') AS INTEGER))
) STRICT;

CREATE INDEX idx_notifications_uid     ON Notifications(uid, notification_id);
CREATE INDEX idx_notifications_request ON Notifications(request_id) WHERE request_id IS NOT NULL;

-- ---------------------------------------------------------------------
PRAGMA user_version = 1;
COMMIT;

-- =====================================================================
-- Pe FIECARE conexiune noua (in db_open(), dupa sqlite3_open_v2), NU in acest fisier:
--   PRAGMA foreign_keys = ON;       -- verifica ca "PRAGMA foreign_keys;" intoarce 1
--   PRAGMA busy_timeout = 5000;
--   PRAGMA synchronous  = NORMAL;   -- sigur in WAL; un fsync mai putin la fiecare commit
--   PRAGMA cache_size   = -2000;
-- La pornire:  PRAGMA user_version;  -> 0 = baza noua: ruleaza acest fisier; >= 1 = ruleaza migrarile.
-- Periodic:    DELETE FROM Sessions WHERE expires_at < strftime('%s','now');   si   PRAGMA optimize;
-- =====================================================================
