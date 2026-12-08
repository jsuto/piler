-- Brings the schema of an existing piler database up to date.
--
-- Run on the piler database (the current database, see DATABASE()). Every
-- change is made only if it is needed, so the script can run on every update
-- or start: run again, it changes nothing and does not rebuild large tables.
-- Works with MariaDB and MySQL.
--
-- To add a change, guard it like the ones below: put the statement into @query
-- only if information_schema shows that it is needed, otherwise 'DO 0'.
-- Match the old definition, not "differs from the new one": an admin may have
-- widened a column, and that must not be undone.


-- timestamp.hash_value: varchar(128)

SET @query = IF((SELECT COUNT(*) FROM information_schema.columns WHERE table_schema = DATABASE() AND table_name = 'timestamp' AND column_name = 'hash_value' AND (data_type = 'char' OR (data_type = 'varchar' AND character_maximum_length < 128))) > 0,
   'alter table `timestamp` change column hash_value hash_value varchar(128) default null', 'DO 0');
PREPARE stmt FROM @query;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;


-- sph_index: blob columns for long recipient lists (blob(n) is stored as blob)

SET @query = IF((SELECT COUNT(*) FROM information_schema.columns WHERE table_schema = DATABASE() AND table_name = 'sph_index' AND column_name = 'to' AND data_type IN ('char', 'varchar', 'tinytext', 'text', 'tinyblob')) > 0,
   'alter table sph_index change column `to` `to` blob(8192) default null', 'DO 0');
PREPARE stmt FROM @query;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

SET @query = IF((SELECT COUNT(*) FROM information_schema.columns WHERE table_schema = DATABASE() AND table_name = 'sph_index' AND column_name = 'fromdomain' AND data_type IN ('char', 'varchar')) > 0,
   'alter table sph_index change column fromdomain fromdomain tinyblob default null', 'DO 0');
PREPARE stmt FROM @query;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

SET @query = IF((SELECT COUNT(*) FROM information_schema.columns WHERE table_schema = DATABASE() AND table_name = 'sph_index' AND column_name = 'todomain' AND data_type IN ('char', 'varchar', 'tinytext', 'text', 'tinyblob')) > 0,
   'alter table sph_index change column todomain todomain blob(512) default null', 'DO 0');
PREPARE stmt FROM @query;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;


-- metadata.subject: blob

SET @query = IF((SELECT COUNT(*) FROM information_schema.columns WHERE table_schema = DATABASE() AND table_name = 'metadata' AND column_name = 'subject' AND data_type IN ('char', 'varchar', 'tinytext', 'text', 'tinyblob')) > 0,
   'alter table metadata change column subject `subject` blob(512) default null', 'DO 0');
PREPARE stmt FROM @query;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;


-- metadata.message_id: varbinary(255), stored byte-exact

SET @query = IF((SELECT COUNT(*) FROM information_schema.columns WHERE table_schema = DATABASE() AND table_name = 'metadata' AND column_name = 'message_id' AND data_type IN ('char', 'varchar') AND character_maximum_length <= 255) > 0,
   'alter table metadata change column `message_id` `message_id` varbinary(255) not null', 'DO 0');
PREPARE stmt FROM @query;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;


-- attachment.name: blob

SET @query = IF((SELECT COUNT(*) FROM information_schema.columns WHERE table_schema = DATABASE() AND table_name = 'attachment' AND column_name = 'name' AND data_type IN ('char', 'varchar', 'tinytext', 'text', 'tinyblob')) > 0,
   'alter table attachment change column `name` `name` blob default null', 'DO 0');
PREPARE stmt FROM @query;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;


-- audit.ipaddr: varchar(39) for IPv6 addresses

SET @query = IF((SELECT COUNT(*) FROM information_schema.columns WHERE table_schema = DATABASE() AND table_name = 'audit' AND column_name = 'ipaddr' AND data_type IN ('char', 'varchar') AND character_maximum_length < 39) > 0,
   'alter table audit change column ipaddr ipaddr varchar(39) not null', 'DO 0');
PREPARE stmt FROM @query;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;


-- `group` was renamed to usergroup

SET @query = IF((SELECT COUNT(*) FROM information_schema.tables WHERE table_schema = DATABASE() AND table_type = 'BASE TABLE' AND table_name = 'group') > 0
             AND (SELECT COUNT(*) FROM information_schema.tables WHERE table_schema = DATABASE() AND table_name = 'usergroup') = 0,
   'RENAME TABLE `group` TO usergroup', 'DO 0');
PREPARE stmt FROM @query;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;


-- index for the purge query

SET @query = IF((SELECT COUNT(*) FROM information_schema.statistics WHERE table_schema = DATABASE() AND table_name = 'metadata' AND index_name = 'metadata_idx_purge') = 0,
   'create index metadata_idx_purge on metadata(deleted, retained)', 'DO 0');
PREPARE stmt FROM @query;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;


-- index for finding the oldest messages

SET @query = IF((SELECT COUNT(*) FROM information_schema.statistics WHERE table_schema = DATABASE() AND table_name = 'metadata' AND index_name = 'metadata_idx_oldest') = 0,
   'create index metadata_idx_oldest on metadata(deleted, sent)', 'DO 0');
PREPARE stmt FROM @query;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;
