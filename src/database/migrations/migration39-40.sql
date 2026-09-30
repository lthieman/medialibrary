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
