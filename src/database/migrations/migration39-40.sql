"ALTER TABLE " + Subscription::Table::Name + " ADD COLUMN description TEXT",
"ALTER TABLE " + Subscription::Table::Name + " ADD COLUMN author TEXT",
"ALTER TABLE " + Subscription::Table::Name + " ADD COLUMN website TEXT",
"ALTER TABLE " + Subscription::Table::Name + " ADD COLUMN copyright TEXT",
"ALTER TABLE " + Subscription::Table::Name + " ADD COLUMN language TEXT",
"ALTER TABLE " + Subscription::Table::Name +
    " ADD COLUMN artwork_is_owned BOOLEAN NOT NULL DEFAULT FALSE",

SubscriptionEpisode::schema( SubscriptionEpisode::Table::Name, 40 ),
SubscriptionEpisode::index( SubscriptionEpisode::Indexes::MediaId, 40 ),

"DROP TRIGGER " + Service::triggerName( Service::Triggers::UpdateMediaCounters, 40 ),
Service::trigger( Service::Triggers::UpdateMediaCounters, 40 ),

"UPDATE " + Service::Table::Name + " SET"
    " nb_media = (SELECT TOTAL(nb_media) FROM " + Subscription::Table::Name +
        " WHERE service_id = id_service)",

"DROP TRIGGER " + Folder::triggerName( Folder::Triggers::UpdateNbMediaOnIndex, 39 ),
Folder::trigger( Folder::Triggers::UpdateNbMediaOnIndex, 40 ),
"DROP TRIGGER " + Folder::triggerName( Folder::Triggers::UpdateNbMediaOnUpdate, 39 ),
Folder::trigger( Folder::Triggers::UpdateNbMediaOnUpdate, 40 ),

"UPDATE " + Folder::Table::Name + " SET"
    " nb_audio = (SELECT COUNT(*) FROM " + Media::Table::Name +
        " WHERE folder_id = id_folder AND type = " +
        utils::enum_to_string( IMedia::Type::Audio ) + "),"
    " duration = (SELECT TOTAL(IIF(duration > 0, duration, 0)) FROM " +
        Media::Table::Name + " WHERE folder_id = id_folder)",

"DROP INDEX " + Media::indexName( Media::Indexes::Title, 39 ),
Media::index( Media::Indexes::Title, 40 ),
Artist::index( Artist::Indexes::Name, 40 ),
Album::index( Album::Indexes::TitleAlpha, 40 ),

"CREATE TEMPORARY TABLE " + Media::FtsTable::Name + "_backup AS"
    " SELECT rowid AS id, title, labels FROM " + Media::FtsTable::Name,
"DROP TABLE " + Media::FtsTable::Name,
Media::schema( Media::FtsTable::Name, 40 ),
"INSERT INTO " + Media::FtsTable::Name + "(rowid, title, labels)"
    " SELECT id, title, labels FROM " + Media::FtsTable::Name + "_backup",
"DROP TABLE " + Media::FtsTable::Name + "_backup",

"CREATE TEMPORARY TABLE " + Album::FtsTable::Name + "_backup AS"
    " SELECT rowid AS id, title, artist FROM " + Album::FtsTable::Name,
"DROP TABLE " + Album::FtsTable::Name,
Album::schema( Album::FtsTable::Name, 40 ),
"INSERT INTO " + Album::FtsTable::Name + "(rowid, title, artist)"
    " SELECT id, title, artist FROM " + Album::FtsTable::Name + "_backup",
"DROP TABLE " + Album::FtsTable::Name + "_backup",

"CREATE TEMPORARY TABLE " + Artist::FtsTable::Name + "_backup AS"
    " SELECT rowid AS id, name FROM " + Artist::FtsTable::Name,
"DROP TABLE " + Artist::FtsTable::Name,
Artist::schema( Artist::FtsTable::Name, 40 ),
"INSERT INTO " + Artist::FtsTable::Name + "(rowid, name)"
    " SELECT id, name FROM " + Artist::FtsTable::Name + "_backup",
"DROP TABLE " + Artist::FtsTable::Name + "_backup",

"CREATE TEMPORARY TABLE " + Genre::FtsTable::Name + "_backup AS"
    " SELECT rowid AS id, name FROM " + Genre::FtsTable::Name,
"DROP TABLE " + Genre::FtsTable::Name,
Genre::schema( Genre::FtsTable::Name, 40 ),
"INSERT INTO " + Genre::FtsTable::Name + "(rowid, name)"
    " SELECT id, name FROM " + Genre::FtsTable::Name + "_backup",
"DROP TABLE " + Genre::FtsTable::Name + "_backup",

"CREATE TEMPORARY TABLE " + Folder::FtsTable::Name + "_backup AS"
    " SELECT rowid AS id, name FROM " + Folder::FtsTable::Name,
"DROP TABLE " + Folder::FtsTable::Name,
Folder::schema( Folder::FtsTable::Name, 40 ),
"INSERT INTO " + Folder::FtsTable::Name + "(rowid, name)"
    " SELECT id, name FROM " + Folder::FtsTable::Name + "_backup",
"DROP TABLE " + Folder::FtsTable::Name + "_backup",

"CREATE TEMPORARY TABLE " + MediaGroup::FtsTable::Name + "_backup AS"
    " SELECT rowid AS id, name FROM " + MediaGroup::FtsTable::Name,
"DROP TABLE " + MediaGroup::FtsTable::Name,
MediaGroup::schema( MediaGroup::FtsTable::Name, 40 ),
"INSERT INTO " + MediaGroup::FtsTable::Name + "(rowid, name)"
    " SELECT id, name FROM " + MediaGroup::FtsTable::Name + "_backup",
"DROP TABLE " + MediaGroup::FtsTable::Name + "_backup",

"CREATE TEMPORARY TABLE " + Playlist::FtsTable::Name + "_backup AS"
    " SELECT rowid AS id, name FROM " + Playlist::FtsTable::Name,
"DROP TABLE " + Playlist::FtsTable::Name,
Playlist::schema( Playlist::FtsTable::Name, 40 ),
"INSERT INTO " + Playlist::FtsTable::Name + "(rowid, name)"
    " SELECT id, name FROM " + Playlist::FtsTable::Name + "_backup",
"DROP TABLE " + Playlist::FtsTable::Name + "_backup",

"CREATE TEMPORARY TABLE " + Show::FtsTable::Name + "_backup AS"
    " SELECT rowid AS id, title FROM " + Show::FtsTable::Name,
"DROP TABLE " + Show::FtsTable::Name,
Show::schema( Show::FtsTable::Name, 40 ),
"INSERT INTO " + Show::FtsTable::Name + "(rowid, title)"
    " SELECT id, title FROM " + Show::FtsTable::Name + "_backup",
"DROP TABLE " + Show::FtsTable::Name + "_backup",

"CREATE TEMPORARY TABLE " + Subscription::FtsTable::Name + "_backup AS"
    " SELECT rowid AS id, name FROM " + Subscription::FtsTable::Name,
"DROP TABLE " + Subscription::FtsTable::Name,
Subscription::schema( Subscription::FtsTable::Name, 40 ),
"INSERT INTO " + Subscription::FtsTable::Name + "(rowid, name)"
    " SELECT id, name FROM " + Subscription::FtsTable::Name + "_backup",
"DROP TABLE " + Subscription::FtsTable::Name + "_backup",
