Composer::schema( Composer::Table::Name, 41 ),

"ALTER TABLE " + Media::Table::Name + " ADD COLUMN composer_id UNSIGNED INTEGER",

Composer::trigger( Composer::Triggers::UpdateOnMediaComposerIdChange, 41 ),
Composer::trigger( Composer::Triggers::UpdateIsPresent, 41 ),
Composer::trigger( Composer::Triggers::UpdateOnTrackDelete, 41 ),
Composer::trigger( Composer::Triggers::DeleteEmpty, 41 ),
