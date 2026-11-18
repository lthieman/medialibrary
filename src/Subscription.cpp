/*****************************************************************************
 * Media Library
 *****************************************************************************
 * Copyright (C) 2022-2026 Hugo Beauzée-Luyssen, Videolabs, VideoLAN
 *
 * Authors: Hugo Beauzée-Luyssen <hugo@beauzee.fr>
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation; either version 2.1 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with this program; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston MA 02110-1301, USA.
 *****************************************************************************/

#if HAVE_CONFIG_H
# include "config.h"
#endif

#include "Subscription.h"
#include "Media.h"
#include "File.h"
#include "MediaLibrary.h"
#include "parser/Task.h"
#include "thumbnails/ArtworkFetcher.h"
#include "medialibrary/ICacher.h"
#include "medialibrary/filesystem/Errors.h"
#include "utils/File.h"
#include "utils/Filename.h"
#include "utils/ModificationsNotifier.h"
#include "utils/Url.h"
#include "utils/Enums.h"
#include "logging/Logger.h"

#include "database/SqliteTools.h"
#include "database/SqliteQuery.h"

namespace medialibrary
{

const std::string Subscription::Table::Name = "Subscription";
const std::string Subscription::Table::PrimaryKeyColumn = "id_subscription";
int64_t Subscription::*const Subscription::Table::PrimaryKey = &Subscription::m_id;
const std::string Subscription::FtsTable::Name = "SubscriptionFts";
const std::string Subscription::MediaRelationTable::Name = "SubscriptionMediaRelation";

Subscription::Subscription( MediaLibraryPtr ml, sqlite::Row& row )
    : m_ml( ml )
    , m_id( row.extract<decltype(m_id)>() )
    , m_service( row.extract<decltype(m_service)>() )
    , m_name( row.extract<decltype(m_name)>() )
    , m_parentId( row.extract<decltype(m_parentId)>() )
    , m_cachedSize( row.extract<decltype(m_cachedSize)>() )
    , m_maxCachedMedia( row.extract<decltype(m_maxCachedMedia)>() )
    , m_maxCacheSize( row.extract<decltype(m_maxCacheSize)>() )
    , m_newMediaNotification( row.extract<decltype(m_newMediaNotification)>() )
    , m_nbUnplayedMedia( row.extract<decltype(m_nbUnplayedMedia)>() )
    , m_nbMedia( row.extract<decltype(m_nbMedia)>() )
    , m_artworkMRL( row.extract<decltype(m_artworkMRL)>() )
    , m_description( row.extract<decltype(m_description)>() )
    , m_author( row.extract<decltype(m_author)>() )
    , m_website( row.extract<decltype(m_website)>() )
    , m_copyright( row.extract<decltype(m_copyright)>() )
    , m_language( row.extract<decltype(m_language)>() )
    , m_artworkIsOwned( row.extract<decltype(m_artworkIsOwned)>() )
{
    assert( row.hasRemainingColumns() == false );
    if ( m_artworkIsOwned == true )
        m_artworkMRL = utils::file::toMrl( m_ml->thumbnailPath() + m_artworkMRL );
}

Subscription::Subscription( MediaLibraryPtr ml, IService::Type service,
                            std::string name, std::string artworkMRL,
                            int64_t parentId, Metadata metadata )
    : m_ml( ml )
    , m_id( 0 )
    , m_service( service )
    , m_name( std::move( name ) )
    , m_parentId( parentId )
    , m_cachedSize( 0 )
    , m_maxCachedMedia( -1 )
    , m_maxCacheSize( -1 )
    , m_newMediaNotification( -1 )
    , m_nbUnplayedMedia( 0 )
    , m_nbMedia( 0 )
    , m_artworkMRL( std::move( artworkMRL ) )
    , m_description( std::move( metadata.description ) )
    , m_author( std::move( metadata.author ) )
    , m_website( std::move( metadata.website ) )
    , m_copyright( std::move( metadata.copyright ) )
    , m_language( std::move( metadata.language ) )
    , m_artworkIsOwned( false )
{
}

int64_t Subscription::id() const
{
    return m_id;
}

IService::Type Subscription::service() const
{
    return m_service;
}

const std::string& Subscription::name() const
{
    return m_name;
}

Query<ISubscription> Subscription::childSubscriptions( const QueryParameters* params ) const
{
    std::string req = "FROM " + Table::Name + " c WHERE parent_id = ?";
    return make_query<Subscription, ISubscription>( m_ml, "c.*", req,
                                                orderBy( params ), m_id ).build();
}

SubscriptionPtr Subscription::parent()
{
    if ( m_parentId == 0 )
        return nullptr;
    return fetch( m_ml, m_parentId );
}

Query<IMedia> Subscription::media( const QueryParameters* params ) const
{
    return Media::fromSubscription( m_ml, m_id, params );
}

Query<IMedia> Subscription::search(const std::string &pattern, const QueryParameters* params ) const
{
    return Media::searchInSubscription( m_ml, pattern, m_id, params );
}

uint64_t Subscription::cachedSize() const
{
    return m_cachedSize;
}

int32_t Subscription::maxCachedMedia() const
{
    return m_maxCachedMedia;
}

bool Subscription::setMaxCachedMedia( int32_t nbCachedMedia )
{
    if ( m_maxCachedMedia == nbCachedMedia )
        return true;
    if ( nbCachedMedia < 0 )
        nbCachedMedia = -1;
    const std::string req = "UPDATE " + Table::Name +
            " SET max_cached_media = ?1 WHERE id_subscription = ?2";
    if ( sqlite::Tools::executeUpdate( m_ml->getConn(), req,
                                       nbCachedMedia, m_id ) == false )
        return false;
    m_maxCachedMedia = nbCachedMedia;
    return true;
}

int64_t Subscription::maxCacheSize() const
{
    return m_maxCacheSize;
}

bool Subscription::setMaxCacheSize( int64_t maxCacheSize )
{
    if ( m_maxCacheSize == maxCacheSize )
        return true;
    if ( maxCacheSize < 0 )
        maxCacheSize = -1;
    const std::string req = "UPDATE " + Table::Name +
            " SET max_cached_size = ?1 WHERE id_subscription = ?2";
    if ( sqlite::Tools::executeUpdate( m_ml->getConn(), req,
                                       maxCacheSize, m_id ) == false )
        return false;
    m_maxCacheSize = maxCacheSize;
    return true;
}

int8_t Subscription::newMediaNotification() const
{
    return m_newMediaNotification;
}

bool Subscription::setNewMediaNotification( int8_t value )
{
    if ( m_newMediaNotification == value )
        return true;
    if ( value < 0 )
        value = -1;
    else if ( value > 0 )
        value = 1;
    const std::string req = "UPDATE " + Table::Name +
            " SET new_media_notify = ?1 WHERE id_subscription = ?2";
    if ( sqlite::Tools::executeUpdate( m_ml->getConn(), req,
                                       value, m_id ) == false )
        return false;
    m_newMediaNotification = value;
    return true;
}

uint32_t Subscription::nbUnplayedMedia() const
{
    return m_nbUnplayedMedia;
}

uint32_t Subscription::nbMedia() const
{
    return m_nbMedia;
}

const std::string &Subscription::mrl() const
{
    if ( m_mrl.empty() == false )
        return m_mrl;

    auto f = file();
    if ( f == nullptr )
        return m_mrl;

    m_mrl = f->mrl();
    return m_mrl;
}

const std::string &Subscription::artworkMRL() const
{
    return m_artworkMRL;
}

bool Subscription::artworkIsLocal() const
{
    return m_artworkIsOwned == true ||
           utils::url::schemeIs( "file://", m_artworkMRL ) == true;
}

bool Subscription::requestArtwork()
{
    if ( m_artworkMRL.empty() == true )
        return false;
    if ( artworkIsLocal() == true )
        return true;
    return m_ml->artworkFetcher()->requestSubscriptionArtwork( m_id );
}

bool Subscription::fetchArtwork( ICacher& cacher )
{
    if ( m_artworkMRL.empty() == true )
        return false;
    if ( artworkIsLocal() == true )
        return true;

    /* We don't know the image format beforehand, so trust what the feed advertises */
    auto fileName = "subscription_" + std::to_string( m_id ) + "." +
                    utils::url::extension( m_artworkMRL, "jpg" );
    auto destPath = m_ml->thumbnailPath() + fileName;
    if ( cacher.cache( m_artworkMRL, destPath ) != CacheStatus::Success )
    {
        LOG_WARN( "Failed to download subscription artwork ", m_artworkMRL );
        utils::fs::remove( destPath );
        return false;
    }
    static const std::string req = "UPDATE " + Table::Name +
            " SET artwork_mrl = ?, artwork_is_owned = TRUE WHERE " +
            Table::PrimaryKeyColumn + " = ?";
    if ( sqlite::Tools::executeUpdate( m_ml->getConn(), req, fileName, m_id ) == false )
    {
        utils::fs::remove( destPath );
        return false;
    }
    m_artworkMRL = utils::file::toMrl( destPath );
    m_artworkIsOwned = true;
    return true;
}

void Subscription::removeArtwork()
{
    /* Only remove the artworks we downloaded ourselves */
    if ( m_artworkIsOwned == false )
        return;
    try
    {
        utils::fs::remove( utils::url::toLocalPath( m_artworkMRL ) );
    }
    catch ( const fs::errors::Exception& ex )
    {
        LOG_WARN( "Failed to remove subscription artwork ", m_artworkMRL, ": ",
                  ex.what() );
    }
}

std::vector<std::shared_ptr<Subscription>> Subscription::allChildSubscriptions() const
{
    std::vector<std::shared_ptr<Subscription>> res;
    listChildSubscriptions( res );
    return res;
}

void Subscription::listChildSubscriptions(
        std::vector<std::shared_ptr<Subscription>>& res ) const
{
    for ( const auto& c : childSubscriptions( nullptr )->all() )
    {
        auto child = std::static_pointer_cast<Subscription>( c );
        child->listChildSubscriptions( res );
        res.push_back( std::move( child ) );
    }
}

const std::string &Subscription::description() const
{
    return m_description;
}

const std::string &Subscription::author() const
{
    return m_author;
}

const std::string &Subscription::website() const
{
    return m_website;
}

const std::string &Subscription::copyright() const
{
    return m_copyright;
}

const std::string &Subscription::language() const
{
    return m_language;
}

bool Subscription::updateMetadata( Metadata metadata )
{
    /* Keep the current value for the fields the feed doesn't provide anymore */
    auto merge = []( std::string& incoming, const std::string& current ) {
        if ( incoming.empty() == true )
            incoming = current;
        return incoming != current;
    };
    /* |= doesn't short circuit, so every field is merged */
    auto changed = merge( metadata.description, m_description );
    changed |= merge( metadata.author, m_author );
    changed |= merge( metadata.website, m_website );
    changed |= merge( metadata.copyright, m_copyright );
    changed |= merge( metadata.language, m_language );
    if ( changed == false )
        return true;

    static const std::string req = "UPDATE " + Table::Name +
            " SET description = ?, author = ?, website = ?, copyright = ?,"
            " language = ? WHERE " + Table::PrimaryKeyColumn + " = ?";
    if ( sqlite::Tools::executeUpdate( m_ml->getConn(), req, metadata.description,
                                       metadata.author, metadata.website,
                                       metadata.copyright, metadata.language,
                                       m_id ) == false )
        return false;
    m_description = std::move( metadata.description );
    m_author = std::move( metadata.author );
    m_website = std::move( metadata.website );
    m_copyright = std::move( metadata.copyright );
    m_language = std::move( metadata.language );
    return true;
}

bool Subscription::refresh()
{
    auto f = file();
    if ( f == nullptr )
        return false;
    std::shared_ptr<parser::Task> t;
    try
    {
        t = parser::Task::createRefreshTask( m_ml, std::move( f ) );
    }
    catch ( const sqlite::errors::ConstraintUnique& ex )
    {
        LOG_INFO( "Failed to schedule a refresh of subscription #", m_id, ": ",
                  ex.what(), ". Assuming it is already scheduled" );
        return true;
    }
    if ( t == nullptr )
        return false;
    auto parser = m_ml->getParser();
    if ( parser == nullptr )
        return false;
    parser->parse( std::move( t ) );
    return true;
}

std::shared_ptr<File> Subscription::file() const
{
    const std::string req = "SELECT * FROM " + File::Table::Name +
            " WHERE subscription_id = ?";
    return File::fetch( m_ml, req, m_id );
}

Query<Media> Subscription::cachedMedia( bool evictableOnly ) const
{
    if ( evictableOnly == true )
    {
        const std::string req = "FROM " + Media::Table::Name + " m "
                " INNER JOIN " + MediaRelationTable::Name + " mrt "
                " ON m.id_media = mrt.media_id"
                " WHERE mrt.subscription_id = ? AND"
                " EXISTS(SELECT id_file FROM " + File::Table::Name +
                " WHERE media_id = m.id_media AND type = ? AND"
                " (cache_type = ? OR m.play_count > 0))";
        const std::string order = " ORDER BY m.play_count DESC, m.release_date ASC";
        return make_query<Media>( m_ml, "m.*", req, order, m_id,
                        IFile::Type::Cache, File::CacheType::Automatic ).build();
    }
    const std::string req = "FROM " + Media::Table::Name + " m "
                " INNER JOIN " + MediaRelationTable::Name + " mrt "
                " ON m.id_media = mrt.media_id"
                " WHERE mrt.subscription_id = ? AND"
                " EXISTS(SELECT id_file FROM " + File::Table::Name +
                " WHERE media_id = m.id_media AND type = ?)";
    const std::string order = " ORDER BY m.play_count DESC, m.release_date ASC";
    return make_query<Media>( m_ml, "m.*", req, order, m_id,
                    IFile::Type::Cache ).build();
}

std::vector<std::shared_ptr<Media>> Subscription::uncachedMedia( bool autoOnly ) const
{
    std::string req = "WITH newest_media(id_media) AS ("
                "SELECT m.id_media FROM " + Media::Table::Name + " m"
                " INNER JOIN " + MediaRelationTable::Name + " mrt"
                " ON m.id_media = mrt.media_id"
                " WHERE mrt.subscription_id = ?1"
                " ORDER BY m.release_date DESC"
                // it's easier to use IFNULL than IIF here, which is why the first
                // SELECT is written as to return NULL if the setting is set to -1
                " LIMIT IFNULL( "
                    "(SELECT max_cached_media FROM " + Table::Name +
                        " WHERE id_subscription = ?1 AND max_cached_media >= 0),"
                    "(SELECT nb_cached_media_per_subscription FROM Settings)"
                ")"
            ")"
            " SELECT m.* FROM " + Media::Table::Name + " m "
            " INNER JOIN " + MediaRelationTable::Name + " mrt "
            " ON m.id_media = mrt.media_id"
            " WHERE mrt.subscription_id = ?1 AND"
            " m.id_media IN (SELECT id_media FROM newest_media) AND"
            " NOT EXISTS(SELECT id_file FROM " + File::Table::Name +
            " WHERE media_id = m.id_media AND type = ?2)" +
            ( autoOnly == true ? " AND mrt.auto_cache_handled = 0" : "" ) +
            " ORDER BY m.release_date DESC";
    return Media::fetchAll<Media>( m_ml, req, m_id, IFile::Type::Cache );
}

std::vector<std::shared_ptr<Media>> Subscription::prepareAutomaticCache()
{
    static const std::string handledReq = "UPDATE " + MediaRelationTable::Name +
            " SET auto_cache_handled = 1 WHERE subscription_id = ?"
            " AND auto_cache_handled = 0";
    static const std::string pendingReq = "UPDATE " + MediaRelationTable::Name +
            " SET auto_cache_handled = 0 WHERE subscription_id = ? AND media_id = ?";
    auto t = m_ml->getConn()->newTransaction();
    auto pending = uncachedMedia( true );
    if ( sqlite::Tools::executeUpdate( m_ml->getConn(), handledReq, m_id ) == false )
        return {};
    for ( const auto& m : pending )
    {
        if ( sqlite::Tools::executeUpdate( m_ml->getConn(), pendingReq,
                                           m_id, m->id() ) == false )
            return {};
    }
    t->commit();
    return pending;
}

bool Subscription::markCacheAsHandled( const Media& m )
{
    static const std::string req = "UPDATE " + MediaRelationTable::Name +
            " SET auto_cache_handled = 1 WHERE subscription_id = ? AND media_id = ?";
    return sqlite::Tools::executeUpdate( m_ml->getConn(), req, m_id, m.id() );
}

bool Subscription::markCacheAsUnhandled( MediaLibraryPtr ml, int64_t subscriptionId,
                                         int64_t mediaId )
{
    static const std::string req = "UPDATE " + MediaRelationTable::Name +
            " SET auto_cache_handled = 0 WHERE subscription_id = ? AND media_id = ?";
    return sqlite::Tools::executeUpdate( ml->getConn(), req, subscriptionId, mediaId );
}

bool Subscription::addMedia( Media& m )
{
    if ( addMedia( m_ml, m_id, m.id() ) == false )
        return false;
    if ( m.playCount() == 0 )
        ++m_nbUnplayedMedia;
    ++m_nbMedia;
    return true;
}

bool Subscription::addMedia( MediaLibraryPtr ml, int64_t subscriptionId, int64_t mediaId )
{
    const std::string req = "INSERT INTO " + MediaRelationTable::Name +
            "(media_id, subscription_id) VALUES(?, ?)";
    return sqlite::Tools::executeUpdate( ml->getConn(), req, mediaId, subscriptionId );
}

bool Subscription::removeMedia( int64_t mediaId )
{
    auto media = m_ml->media( mediaId );
    if ( media == nullptr )
        return false;

    const std::string req = "DELETE FROM " + MediaRelationTable::Name +
            " WHERE media_id = ? AND subscription_id = ?";
    if ( sqlite::Tools::executeDelete( m_ml->getConn(), req, mediaId, m_id ) == false )
        return false;

    if ( media->playCount() == 0 )
        --m_nbUnplayedMedia;
    --m_nbMedia;
    return true;
}

std::shared_ptr<Subscription> Subscription::addChildSubscription( std::string name,
                                                                  std::string artworkMRL )
{
    return create( m_ml, m_service, std::move( name ), std::move( artworkMRL ),
                   m_id );
}

std::unordered_set<int64_t> Subscription::mediaIds() const
{
    const std::string req = "SELECT media_id FROM " + MediaRelationTable::Name +
            " WHERE subscription_id = ?";
    std::unordered_set<int64_t> res;
    OPEN_READ_CONTEXT( ctx, m_ml->getConn() );
    sqlite::Statement stmt{ req };
    stmt.execute( m_id );
    for ( auto row = stmt.row(); row != nullptr; row = stmt.row() )
    {
        int64_t mediaId;
        row >> mediaId;
        res.insert( mediaId );
    }
    return res;
}

bool Subscription::removeStaleMedia( const std::unordered_set<int64_t>& currentMediaIds )
{
    const std::string req = "SELECT mrt.media_id FROM " + MediaRelationTable::Name + " mrt"
            " INNER JOIN " + Media::Table::Name + " m ON m.id_media = mrt.media_id"
            " WHERE mrt.subscription_id = ? AND m.last_position < 0 AND m.last_time < 0"
            " AND NOT EXISTS(SELECT id_file FROM " + File::Table::Name +
            " WHERE media_id = m.id_media AND type = ?)";
    std::vector<int64_t> staleMediaIds;
    {
        OPEN_READ_CONTEXT( ctx, m_ml->getConn() );
        sqlite::Statement stmt{ req };
        stmt.execute( m_id, IFile::Type::Cache );
        for ( auto row = stmt.row(); row != nullptr; row = stmt.row() )
        {
            int64_t mediaId;
            row >> mediaId;
            if ( currentMediaIds.count( mediaId ) == 0 )
                staleMediaIds.push_back( mediaId );
        }
    }
    auto res = true;
    for ( auto mediaId : staleMediaIds )
    {
        if ( removeMediaIfStale( mediaId ) == false )
        {
            res = false;
            break;
        }
    }
    reloadMediaCounters();
    return res;
}

bool Subscription::removeMediaIfStale( int64_t mediaId )
{
    const std::string req = "DELETE FROM " + MediaRelationTable::Name +
            " WHERE media_id = ?1 AND subscription_id = ?2"
            " AND EXISTS(SELECT 1 FROM " + Media::Table::Name +
                " WHERE id_media = ?1 AND last_position < 0 AND last_time < 0)"
            " AND NOT EXISTS(SELECT 1 FROM " + File::Table::Name +
                " WHERE media_id = ?1 AND type = ?3)";
    return sqlite::Tools::executeDelete( m_ml->getConn(), req, mediaId, m_id,
                                         IFile::Type::Cache );
}

void Subscription::reloadMediaCounters()
{
    const std::string req = "SELECT nb_unplayed_media, nb_media FROM " + Table::Name +
            " WHERE id_subscription = ?";
    OPEN_READ_CONTEXT( ctx, m_ml->getConn() );
    sqlite::Statement stmt{ req };
    stmt.execute( m_id );
    auto row = stmt.row();
    if ( row == nullptr )
        return;
    row >> m_nbUnplayedMedia >> m_nbMedia;
}

void Subscription::createTable( sqlite::Connection* connection )
{
    sqlite::Tools::executeRequest( connection,
                                   schema( Table::Name, Settings::DbModelVersion ) );
    sqlite::Tools::executeRequest( connection,
                                   schema( FtsTable::Name, Settings::DbModelVersion ) );
    sqlite::Tools::executeRequest( connection,
                                   schema( MediaRelationTable::Name, Settings::DbModelVersion ) );
}

void Subscription::createTriggers( sqlite::Connection* connection )
{
    sqlite::Tools::executeRequest( connection,
            trigger( Triggers::PropagateTaskDeletion, Settings::DbModelVersion ) );
    sqlite::Tools::executeRequest( connection,
            trigger( Triggers::IncrementCachedSize, Settings::DbModelVersion ) );
    sqlite::Tools::executeRequest( connection,
            trigger( Triggers::DecrementCachedSize, Settings::DbModelVersion ) );
    sqlite::Tools::executeRequest( connection,
            trigger( Triggers::DecrementCachedSizeOnRemoval, Settings::DbModelVersion ) );
    sqlite::Tools::executeRequest( connection,
            trigger( Triggers::IncrementMediaCounters, Settings::DbModelVersion ) );
    sqlite::Tools::executeRequest( connection,
            trigger( Triggers::DecrementMediaCounters, Settings::DbModelVersion ) );
    sqlite::Tools::executeRequest( connection,
            trigger( Triggers::DecrementMediaCountersOnDestroy, Settings::DbModelVersion ) );
    sqlite::Tools::executeRequest( connection,
            trigger( Triggers::UpdateUnplayedMedia, Settings::DbModelVersion ) );
    sqlite::Tools::executeRequest( connection,
            trigger( Triggers::InsertFts, Settings::DbModelVersion ) );
    sqlite::Tools::executeRequest( connection,
            trigger( Triggers::UpdateFts, Settings::DbModelVersion ) );
    sqlite::Tools::executeRequest( connection,
            trigger( Triggers::DeleteFts, Settings::DbModelVersion ) );
}

void Subscription::createIndexes( sqlite::Connection* connection )
{
    sqlite::Tools::executeRequest( connection,
                                   index( Indexes::ServiceId, Settings::DbModelVersion ) );
    sqlite::Tools::executeRequest( connection,
                                   index( Indexes::RelationMediaId, Settings::DbModelVersion ) );
    sqlite::Tools::executeRequest( connection,
                                   index( Indexes::RelationSubscriptionId, Settings::DbModelVersion ) );
}

std::string Subscription::schema( const std::string& name, uint32_t dbModel )
{
    assert( dbModel >= 37 );
    if ( name == FtsTable::Name )
    {
        assert( dbModel >= 38 );
        if ( dbModel < 40 )
            return "CREATE VIRTUAL TABLE " + FtsTable::Name +
                   " USING FTS3(name)";
        return "CREATE VIRTUAL TABLE " + FtsTable::Name +
               " USING FTS3(name,tokenize=unicode61 \"remove_diacritics=2\")";
    }
    else if ( name == MediaRelationTable::Name )
    {
        return "CREATE TABLE " + MediaRelationTable::Name +
               "("
                   "media_id UNSIGNED INTEGER,"
                   "subscription_id UNSIGNED INTEGER,"
                   "auto_cache_handled BOOLEAN NOT NULL DEFAULT 0,"
                   "UNIQUE(media_id, subscription_id) ON CONFLICT FAIL,"
                   /*
                    * We can't use a foreign key CASCADE clause since the order in
                    * which the operations would happen is undefined, and we could
                    * remove the relation table entry before executing any trigger
                    * requiring the relation table entry to work.
                    */
                   "FOREIGN KEY(media_id) REFERENCES " + Media::Table::Name + "("
                       + Media::Table::PrimaryKeyColumn + ") ON DELETE NO ACTION,"
                   "FOREIGN KEY(subscription_id) REFERENCES " + Table::Name + "("
                       + Table::PrimaryKeyColumn + ") ON DELETE CASCADE"
               ")";
    }
    assert( name == Table::Name );
    if ( dbModel < 38 )
    {
        return "CREATE TABLE " + Table::Name +
               "("
                   + Table::PrimaryKeyColumn + " INTEGER PRIMARY KEY AUTOINCREMENT,"
                   "service_id UNSIGNED INTEGER NOT NULL,"
                   "name TEXT NOT NULL,"
                   "parent_id UNSIGNED INTEGER,"
                   "cached_size UNSIGNED INTEGER NOT NULL DEFAULT 0,"
                   "max_cached_media INTEGER NOT NULL DEFAULT -1,"
                   "max_cached_size INTEGER NOT NULL DEFAULT -1,"
                   "new_media_notify INTEGER NOT NULL DEFAULT -1,"
                   "nb_unplayed_media UNSIGNED INTEGER NOT NULL DEFAULT 0,"
                   "nb_media UNSIGNED INTEGER NOT NULL DEFAULT 0,"
                   "FOREIGN KEY(parent_id) REFERENCES " + Table::Name +
                       "(" + Table::PrimaryKeyColumn + ") ON DELETE CASCADE"
               ")";
    }
    if ( dbModel < 40 )
    {
        return "CREATE TABLE " + Table::Name +
               "("
                   + Table::PrimaryKeyColumn + " INTEGER PRIMARY KEY AUTOINCREMENT,"
                   "service_id UNSIGNED INTEGER NOT NULL,"
                   "name TEXT NOT NULL,"
                   "parent_id UNSIGNED INTEGER,"
                   "cached_size UNSIGNED INTEGER NOT NULL DEFAULT 0,"
                   "max_cached_media INTEGER NOT NULL DEFAULT -1,"
                   "max_cached_size INTEGER NOT NULL DEFAULT -1,"
                   "new_media_notify INTEGER NOT NULL DEFAULT -1,"
                   "nb_unplayed_media UNSIGNED INTEGER NOT NULL DEFAULT 0,"
                   "nb_media UNSIGNED INTEGER NOT NULL DEFAULT 0,"
                   " artwork_mrl TEXT,"
                   "FOREIGN KEY(parent_id) REFERENCES " + Table::Name +
                       "(" + Table::PrimaryKeyColumn + ") ON DELETE CASCADE"
               ")";
    }
    return "CREATE TABLE " + Table::Name +
           "("
               + Table::PrimaryKeyColumn + " INTEGER PRIMARY KEY AUTOINCREMENT,"
               "service_id UNSIGNED INTEGER NOT NULL,"
               "name TEXT NOT NULL,"
               "parent_id UNSIGNED INTEGER,"
               "cached_size UNSIGNED INTEGER NOT NULL DEFAULT 0,"
               "max_cached_media INTEGER NOT NULL DEFAULT -1,"
               "max_cached_size INTEGER NOT NULL DEFAULT -1,"
               "new_media_notify INTEGER NOT NULL DEFAULT -1,"
               "nb_unplayed_media UNSIGNED INTEGER NOT NULL DEFAULT 0,"
               "nb_media UNSIGNED INTEGER NOT NULL DEFAULT 0,"
               " artwork_mrl TEXT,"
               " description TEXT,"
               " author TEXT,"
               " website TEXT,"
               " copyright TEXT,"
               " language TEXT,"
               " artwork_is_owned BOOLEAN NOT NULL DEFAULT FALSE,"
               "FOREIGN KEY(parent_id) REFERENCES " + Table::Name +
                   "(" + Table::PrimaryKeyColumn + ") ON DELETE CASCADE"
           ")";
}

std::string Subscription::trigger( Triggers trigger, uint32_t dbModel )
{
    assert( dbModel >= 37 );

    switch ( trigger )
    {
    case Triggers::PropagateTaskDeletion:
        return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
               " AFTER DELETE ON " + Table::Name +
               " BEGIN"
                   " DELETE FROM " + parser::Task::Table::Name + ";"
               " END";
    case Triggers::IncrementCachedSize:
        return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
               " AFTER INSERT ON " + File::Table::Name +
               " WHEN new.type = " + utils::enum_to_string( IFile::Type::Cache ) +
               " BEGIN"
                   " UPDATE " + Table::Name +
                       " SET cached_size = cached_size + IFNULL(new.size, 0)"
                           " WHERE id_subscription IN"
                           " (SELECT subscription_id FROM " + MediaRelationTable::Name +
                               " WHERE media_id = new.media_id);"
               " END";
    case Triggers::DecrementCachedSize:
        return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
               " AFTER DELETE ON " + File::Table::Name +
               " WHEN old.type = " + utils::enum_to_string( IFile::Type::Cache ) +
               " BEGIN"
                   " UPDATE " + Table::Name +
                       " SET cached_size = cached_size - IFNULL(old.size, 0)"
                           " WHERE id_subscription IN"
                           " (SELECT subscription_id FROM " + MediaRelationTable::Name +
                               " WHERE media_id = old.media_id);"
               " END";
    case Triggers::DecrementCachedSizeOnRemoval:
        return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
               " AFTER DELETE ON " + MediaRelationTable::Name +
               " BEGIN"
                   " UPDATE " + Table::Name +
                       " SET cached_size = cached_size - IFNULL((SELECT size FROM "
                       + File::Table::Name + " WHERE type = " +
                            utils::enum_to_string( IFile::Type::Cache ) +
                            " AND media_id = old.media_id), 0)"
                    " WHERE id_subscription = old.subscription_id;"
               " END";
    case Triggers::IncrementMediaCounters:
        return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
               " AFTER INSERT ON " + MediaRelationTable::Name +
               " BEGIN"
               " UPDATE " + Table::Name + " SET"
                   " nb_media = nb_media + 1,"
                   " nb_unplayed_media = nb_unplayed_media + IIF("
                       "(SELECT play_count FROM " + Media::Table::Name +
                       " WHERE id_media = new.media_id) = 0, 1, 0)"
                   " WHERE id_subscription = new.subscription_id;"
               " END";
    case Triggers::DecrementMediaCounters:
        /*
         * We need to ensure the media still exists in the Media table in this trigger
         * as it will also be invoked recursively when a media gets deleted.
         * However, in the case of a deletion, we won't be able to know the media
         * play count once we reach this trigger, so we need a dedicated trigger
         * for that case and need to ensure we won't decrement twice here
         */
        return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
               " AFTER DELETE ON " + MediaRelationTable::Name +
               " BEGIN"
               " UPDATE " + Table::Name + " SET"
                   " nb_media = nb_media - 1,"
                   " nb_unplayed_media = nb_unplayed_media - "
                       "EXISTS(SELECT id_media FROM " + Media::Table::Name +
                       " WHERE play_count = 0 AND"
                       " id_media = old.media_id)"
                       " WHERE id_subscription = old.subscription_id;"
               " END";
    case Triggers::DecrementMediaCountersOnDestroy:
        return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
               " AFTER DELETE ON " + Media::Table::Name +
               " WHEN old.nb_subscriptions > 0"
               " BEGIN"
               " UPDATE " + Table::Name +
                   " SET nb_unplayed_media = nb_unplayed_media -"
                   " IIF(old.play_count = 0, items.cnt, 0)"
               " FROM (SELECT COUNT(media_id) AS cnt, subscription_id"
                   " FROM " + MediaRelationTable::Name +
                   " WHERE media_id = old.id_media"
                   " GROUP BY subscription_id) AS items"
               " WHERE"
                   " id_subscription = items.subscription_id;"
               " DELETE FROM " + MediaRelationTable::Name + " WHERE "
                   " media_id = old.id_media;"
               " END";
    case Triggers::UpdateUnplayedMedia:
        return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
               " AFTER UPDATE OF play_count ON " + Media::Table::Name +
               " WHEN old.play_count != new.play_count AND"
               " (old.play_count = 0 OR new.play_count = 0)"
               " BEGIN"
               " UPDATE " + Table::Name +
                   " SET nb_unplayed_media = nb_unplayed_media + (items.cnt *"
                   " IIF(new.play_count = 0, 1, -1))"
               " FROM (SELECT COUNT(media_id) AS cnt, subscription_id"
                   " FROM " + MediaRelationTable::Name +
                   " WHERE media_id = old.id_media"
                   " GROUP BY subscription_id) AS items"
               " WHERE"
                   " id_subscription = items.subscription_id;"
               " END";
    case Triggers::InsertFts:
        assert( dbModel >= 38 );
        return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
               " AFTER INSERT ON " + Table::Name +
               " BEGIN"
                   " INSERT INTO " + FtsTable::Name + "(rowid, name)"
                        " VALUES(new.id_subscription, new.name);"
               " END";
    case Triggers::UpdateFts:
        assert( dbModel >= 38 );
        return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
               " AFTER UPDATE OF name ON " + Table::Name +
               " BEGIN"
                   " UPDATE " + FtsTable::Name + " SET name = new.name"
                        " WHERE rowid = new.id_subscription;"
               " END";
    case Triggers::DeleteFts:
        assert( dbModel >= 38 );
        return "CREATE TRIGGER " + triggerName( trigger, dbModel ) +
                    " BEFORE DELETE ON " + Table::Name +
               " BEGIN"
                    " DELETE FROM " + FtsTable::Name +
                        " WHERE rowid = old.id_subscription;"
               " END";
    }
    return "<invalid trigger>";
}

std::string Subscription::triggerName( Triggers trigger, uint32_t dbModel )
{
    UNUSED_IN_RELEASE( dbModel );
    assert( dbModel >= 37 );

    switch ( trigger )
    {
    case Triggers::PropagateTaskDeletion:
        return "subscription_propagate_task_deletion";
    case Triggers::IncrementCachedSize:
        return "subscription_increment_cached_size";
    case Triggers::DecrementCachedSize:
        return "subscription_decrement_cached_size";
    case Triggers::DecrementCachedSizeOnRemoval:
        return "subscription_decrement_cached_size_on_removal";
    case Triggers::IncrementMediaCounters:
        return "subscription_increment_media_counters_on_insert";
    case Triggers::DecrementMediaCounters:
        return "subscription_decrement_media_counters_on_removal";
    case Triggers::DecrementMediaCountersOnDestroy:
        return "subscription_decrement_media_counters_on_media_destroy";
    case Triggers::UpdateUnplayedMedia:
        return "subscription_update_unplayed_media";
    case Triggers::InsertFts:
        return "subscription_insert_fts";
    case Triggers::UpdateFts:
        return "subscription_update_fts";
    case Triggers::DeleteFts:
        return "subscription_delete_fts";
    }
    return "<invalid trigger>";
}

std::string Subscription::index( Indexes index, uint32_t dbModel )
{
    assert( dbModel >= 37 );
    switch ( index )
    {
    case Indexes::ServiceId:
        return "CREATE INDEX " + indexName( index, dbModel ) +
               " ON " + Table::Name + "(service_id)";
    case Indexes::RelationMediaId:
        return "CREATE INDEX " + indexName( index, dbModel ) +
               " ON " + MediaRelationTable::Name + "(media_id)";
    case Indexes::RelationSubscriptionId:
        return "CREATE INDEX " + indexName( index, dbModel ) +
               " ON " + MediaRelationTable::Name + "(subscription_id)";
    default:
        break;
    }
    return "<invalid index>";
}

std::string Subscription::indexName( Indexes index, uint32_t dbModel )
{
    UNUSED_IN_RELEASE( dbModel );
    assert( dbModel >= 37 );
    switch ( index )
    {
    case Indexes::ServiceId:
        return "subscription_service_id_idx";
    case Indexes::RelationMediaId:
        return "subscription_rel_media_id_idx";
    case Indexes::RelationSubscriptionId:
        return "subscription_rel_subscription_id_idx";
    default:
        break;
    }
    return "<invalid index>";
}

bool Subscription::checkDbModel( MediaLibraryPtr ml )
{
    OPEN_READ_CONTEXT( ctx, ml->getConn() );

    auto checkTrigger = [](Triggers t) {
        return sqlite::Tools::checkTriggerStatement(
                    trigger( t, Settings::DbModelVersion ),
                    triggerName( t, Settings::DbModelVersion ) );
    };
    auto checkIndex = [](Indexes i) {
        return sqlite::Tools::checkIndexStatement(
                    index( i, Settings::DbModelVersion ),
                    indexName( i, Settings::DbModelVersion ) );
    };

    return sqlite::Tools::checkTableSchema(
                schema( Table::Name, Settings::DbModelVersion ), Table::Name ) &&
           sqlite::Tools::checkTableSchema(
                schema( FtsTable::Name, Settings::DbModelVersion ), FtsTable::Name ) &&
           sqlite::Tools::checkTableSchema(
                schema( MediaRelationTable::Name, Settings::DbModelVersion ),
                MediaRelationTable::Name ) &&
           checkTrigger( Triggers::PropagateTaskDeletion ) &&
           checkTrigger( Triggers::IncrementCachedSize ) &&
           checkTrigger( Triggers::DecrementCachedSize ) &&
           checkTrigger( Triggers::DecrementCachedSizeOnRemoval ) &&
           checkTrigger( Triggers::IncrementMediaCounters ) &&
           checkTrigger( Triggers::DecrementMediaCounters ) &&
           checkTrigger( Triggers::DecrementMediaCountersOnDestroy ) &&
           checkTrigger( Triggers::UpdateUnplayedMedia ) &&
           checkTrigger( Triggers::InsertFts ) &&
           checkTrigger( Triggers::UpdateFts ) &&
           checkTrigger( Triggers::DeleteFts ) &&
           checkIndex( Indexes::ServiceId ) &&
           checkIndex( Indexes::RelationMediaId ) &&
           checkIndex( Indexes::RelationSubscriptionId );
}

std::shared_ptr<Subscription> Subscription::create( MediaLibraryPtr ml, IService::Type service,
                                                    std::string name, std::string artworkMRL,
                                                    int64_t parentId, Metadata metadata )
{
    auto self = std::make_shared<Subscription>( ml, service, std::move( name ),
                                                std::move( artworkMRL ), parentId,
                                                std::move( metadata ) );
    const std::string req = "INSERT INTO " + Table::Name +
                            "(service_id, name, artwork_mrl, description, author,"
                            " website, copyright, language, parent_id)"
                            " VALUES(?, ?, ?, ?, ?, ?, ?, ?, ?)";
    if ( insert( ml, self, req, service, self->m_name, self->m_artworkMRL,
                 self->m_description, self->m_author, self->m_website,
                 self->m_copyright, self->m_language,
                 sqlite::ForeignKey{ parentId } ) == false )
        return nullptr;
    auto notifier = ml->getNotifier();
    if ( notifier != nullptr )
        notifier->notifySubscriptionCreation( self );
    return self;
}

Query<ISubscription> Subscription::fromService( MediaLibraryPtr ml, IService::Type service,
                                            const QueryParameters* params )
{
    std::string req = "FROM " + Table::Name +
            " c WHERE c.service_id = ? AND c.parent_id IS NULL";
    return make_query<Subscription, ISubscription>( ml, "c.*", req,
                                                orderBy( params ), service ).build();
}

Query<ISubscription> Subscription::searchInService( MediaLibraryPtr ml, IService::Type service,
                                                 const std::string& pattern,
                                                 const QueryParameters* params )
{
    std::string req = "FROM " + Subscription::Table::Name + " WHERE service_id = ?" +
                      " AND " + Subscription::Table::PrimaryKeyColumn + " IN ("
                      "SELECT rowid FROM " + FtsTable::Name + " WHERE name MATCH ?)";

    return make_query<Subscription, ISubscription>( ml, "*", req, orderBy( params ), service,
                                                    sqlite::Tools::sanitizePattern( pattern ) )
        .build();
}

Query<ISubscription> Subscription::fromMedia( MediaLibraryPtr ml, int64_t mediaId,
                                              const QueryParameters* params )
{
    std::string req = "FROM " + Table::Name + " s INNER JOIN " + MediaRelationTable::Name +
                      " cmr ON s." + Table::PrimaryKeyColumn + " = cmr.subscription_id"
                      " WHERE cmr.media_id = ?";
    return make_query<Subscription, ISubscription>( ml, "s.*", req, orderBy( params ), mediaId )
        .build();
}

std::shared_ptr<Subscription> Subscription::fromFile( MediaLibraryPtr ml, int64_t fileId )
{
    const std::string req = "SELECT c.* FROM " + Table::Name + " c"
            " INNER JOIN " + File::Table::Name + " f"
            " ON f.subscription_id = c.id_subscription"
            " WHERE f.id_file = ?";
    return fetch( ml, req, fileId );
}

std::string Subscription::orderBy( const QueryParameters* params )
{
    auto desc = params != nullptr && params->desc;
    std::string order = "ORDER BY name COLLATE UTF8_NATURAL";
    if ( desc )
        order += " DESC";
    return order;
}

}
