alter table timestamp change column hash_value hash_value varchar(128) default null;

alter table sph_index change column `to` `to` blob(8192) default null;
alter table sph_index change column fromdomain fromdomain tinyblob default null;
alter table sph_index change column todomain todomain blob(512) default null;


alter table metadata change column subject `subject` blob(512) default null;
alter table metadata change column `message_id` `message_id` varbinary(255) not null;


SELECT Count(*) INTO @exists FROM information_schema.tables WHERE table_schema = 'piler' AND table_type = 'BASE TABLE' AND table_name = 'group';
SET @query = If(@exists>0, 'RENAME TABLE `group` TO usergroup', 'SELECT 1 from dual');
PREPARE stmt FROM @query;
EXECUTE stmt;

create index if not exists metadata_idx_oldest on metadata(deleted, sent);

alter table attachment change column `name` `name` blob default null;
