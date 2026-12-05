Conductor::schema( Conductor::Table::Name, 44 ),

"ALTER TABLE " + Media::Table::Name + " ADD COLUMN conductor_id UNSIGNED INTEGER",

Conductor::trigger( Conductor::Triggers::UpdateOnMediaConductorIdChange, 44 ),
Conductor::trigger( Conductor::Triggers::UpdateIsPresent, 44 ),
Conductor::trigger( Conductor::Triggers::UpdateOnTrackDelete, 44 ),
Conductor::trigger( Conductor::Triggers::DeleteEmpty, 44 ),
