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
