/*****************************************************************************
 * Media Library
 *****************************************************************************
 * Copyright (C) 2026 Alaric Senat, Videolabs, VideoLAN
 *
 * Authors: Alaric Senat <alaric@videolabs.io>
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

#include "UnitTests.h"
#include "database/SqliteTools.h"

static void SanitizePattern( Tests* )
{
    // "" will become " "" "" *", (without spaces) as all double quotes are
    // escaped, and the pattern itself is enclosed between " *"
    ASSERT_EQ( "\"\"\"\"\"*\"", sqlite::Tools::sanitizePattern( "\"\"" ) );
    ASSERT_EQ( "\"Little Bobby Table*\"", sqlite::Tools::sanitizePattern( "Little Bobby Table" ) );
    ASSERT_EQ( "\"Test \"\" Pattern*\"", sqlite::Tools::sanitizePattern( "Test \" Pattern" ) );
    ASSERT_EQ( "\"It''s a test*\"", sqlite::Tools::sanitizePattern( "It's a test" ) );
    ASSERT_EQ( "\"''\"\"*\"", sqlite::Tools::sanitizePattern( "\'\"" ) );
    ASSERT_EQ( "\"*\"", sqlite::Tools::sanitizePattern( "" ) );
    ASSERT_EQ( "\"Beyoncé 日本語*\"", sqlite::Tools::sanitizePattern( "Beyoncé 日本語" ) );
}

static void RowAccess( Tests* T )
{
    const auto ctx = T->ml->getConn()->acquireReadContext();
    sqlite::Statement stmt{ "SELECT 42, 'second'" };
    stmt.execute();

    auto row = stmt.row();
    ASSERT_TRUE( row != nullptr );
    ASSERT_EQ( 2u, row.nbColumns() );
    ASSERT_TRUE( row.hasRemainingColumns() );

    // Neither random access nor an invalid index advances extraction.
    ASSERT_EQ( "second", row.load<std::string>( 1 ) );
    ASSERT_EQ( 42, row.load<int>( 0 ) );
    ASSERT_THROW( row.load<int>( 2 ), sqlite::errors::ColumnOutOfRange );
    ASSERT_TRUE( row.hasRemainingColumns() );

    ASSERT_EQ( 42, row.extract<int>() );
    ASSERT_TRUE( row.hasRemainingColumns() );

    std::string value;
    row >> value;
    ASSERT_EQ( "second", value );
    ASSERT_FALSE( row.hasRemainingColumns() );

    ASSERT_THROW( row.extract<int>(), sqlite::errors::ColumnOutOfRange );
    ASSERT_THROW( row >> value, sqlite::errors::ColumnOutOfRange );

    // Random access remains valid after sequential extraction is exhausted.
    ASSERT_EQ( 42, row.load<int>( 0 ) );
    ASSERT_FALSE( row.hasRemainingColumns() );

    ASSERT_TRUE( stmt.row() == nullptr );
}

static void EmptyRow( Tests* T )
{
    const auto checkEmpty = []( sqlite::Row row ) {
        ASSERT_TRUE( row == nullptr );
        ASSERT_EQ( 0u, row.nbColumns() );
        ASSERT_FALSE( row.hasRemainingColumns() );

        ASSERT_THROW( row.load<int>( 0 ), sqlite::errors::ColumnOutOfRange );
        ASSERT_THROW( row.extract<int>(), sqlite::errors::ColumnOutOfRange );

        int value;
        ASSERT_THROW( row >> value, sqlite::errors::ColumnOutOfRange );
    };

    checkEmpty( sqlite::Row{} );

    const auto ctx = T->ml->getConn()->acquireReadContext();
    sqlite::Statement stmt{ "SELECT 1 WHERE 0" };
    stmt.execute();

    checkEmpty( stmt.row() );
}

static void CachedStatementBindings( Tests* T )
{
    const auto ctx = T->ml->getConn()->acquireReadContext();
    const std::string req = "SELECT ?1, ?2 IS NULL, ?3 IS NULL UNION ALL SELECT 99, 0, 0";

    // Release the statement before consuming every row.
    {
        sqlite::Statement stmt{ req };
        stmt.execute( 7, std::string( 4096, 'a' ), 42 );

        auto row = stmt.row();
        ASSERT_TRUE( row != nullptr );
        ASSERT_EQ( 7, row.extract<int>() );
        ASSERT_FALSE( row.extract<bool>() );
        ASSERT_FALSE( row.extract<bool>() );
    }

    // Reuse must restart the result set and leave omitted parameters NULL.
    {
        sqlite::Statement stmt{ req };
        stmt.execute( 8 );

        auto row = stmt.row();
        ASSERT_TRUE( row != nullptr );
        ASSERT_EQ( 8, row.extract<int>() );
        ASSERT_TRUE( row.extract<bool>() );
        ASSERT_TRUE( row.extract<bool>() );

        row = stmt.row();
        ASSERT_TRUE( row != nullptr );
        ASSERT_EQ( 99, row.extract<int>() );

        ASSERT_TRUE( stmt.row() == nullptr );
    }

    // Reuse after completion must also clear the old bindings.
    sqlite::Statement stmt{ req };
    stmt.execute();

    auto row = stmt.row();
    ASSERT_TRUE( row != nullptr );
    ASSERT_EQ( 0, row.extract<int>() ); // SQLite decodes an unbound NULL as zero.
    ASSERT_TRUE( row.extract<bool>() );
    ASSERT_TRUE( row.extract<bool>() );
}

static void TemporaryStrings( Tests* T )
{
    const auto ctx = T->ml->getConn()->acquireReadContext();
    sqlite::Statement stmt{ "SELECT ?, ?" };
    stmt.execute( std::vector<std::string>{ std::string( 4096, 'a' ), "artist's song" } );

    auto row = stmt.row();
    ASSERT_TRUE( row != nullptr );
    ASSERT_EQ( std::string( 4096, 'a' ), row.extract<std::string>() );
    ASSERT_EQ( "artist's song", row.extract<std::string>() );

    ASSERT_TRUE( stmt.row() == nullptr );
}

static void ScalarAndLists( Tests* T )
{
    const auto ctx = T->ml->getConn()->acquireReadContext();
    const std::string req = "SELECT " + sqlite::Tools::placeholders( 4 );
    const int64_t wide = int64_t{ 1 } << 40;

    {
        const std::vector<int64_t> values{ wide, -wide };
        sqlite::Statement stmt{ req };
        stmt.execute( 7, values, 9 );

        auto row = stmt.row();
        ASSERT_TRUE( row != nullptr );
        ASSERT_EQ( 7, row.extract<int>() );
        ASSERT_EQ( wide, row.extract<int64_t>() );
        ASSERT_EQ( -wide, row.extract<int64_t>() );
        ASSERT_EQ( 9, row.extract<int>() );

        ASSERT_TRUE( stmt.row() == nullptr );
    }

    // Reuse the same SQL with different values and a temporary parameter tuple.
    sqlite::Statement stmt{ req };
    stmt.execute( std::make_tuple( 5, std::vector<int>{ 10, 20 }, 6 ) );

    auto row = stmt.row();
    ASSERT_TRUE( row != nullptr );

    for ( const auto expected : { 5, 10, 20, 6 } )
        ASSERT_EQ( expected, row.extract<int>() );

    ASSERT_TRUE( stmt.row() == nullptr );
}

static void EmptyLists( Tests* T )
{
    const auto ctx = T->ml->getConn()->acquireReadContext();
    const std::vector<int> empty;

    {
        sqlite::Statement stmt{ "SELECT ?, ?, ?" };
        stmt.execute( empty, 1, std::make_tuple( empty, 2, std::tuple<>{} ), empty, 3, empty );

        auto row = stmt.row();
        ASSERT_TRUE( row != nullptr );

        for ( const auto expected : { 1, 2, 3 } )
            ASSERT_EQ( expected, row.extract<int>() );

        ASSERT_TRUE( stmt.row() == nullptr );
    }

    // An empty IN list must not shift the pagination parameters.
    const auto req = "SELECT ? WHERE ? IN (" + sqlite::Tools::placeholders( 0 ) + ") LIMIT ? OFFSET ?";
    sqlite::Statement stmt{ req };
    stmt.execute( 42, 42, empty, 1, 0 );

    ASSERT_TRUE( stmt.row() == nullptr );
}

static void NestedLists( Tests* T )
{
    const auto ctx = T->ml->getConn()->acquireReadContext();
    const std::vector<std::tuple<int64_t, std::vector<std::string>>> values{
        { 42, { "first", "second" } }, { 43, {} },
    };
    const auto params = std::make_tuple( 7, values, std::vector<std::string>{}, 9 );

    sqlite::Statement stmt{ "SELECT " + sqlite::Tools::placeholders( 6 ) };
    stmt.execute( params );

    auto row = stmt.row();
    ASSERT_TRUE( row != nullptr );
    ASSERT_EQ( 7, row.extract<int>() );
    ASSERT_EQ( 42, row.extract<int64_t>() );
    ASSERT_EQ( "first", row.extract<std::string>() );
    ASSERT_EQ( "second", row.extract<std::string>() );
    ASSERT_EQ( 43, row.extract<int64_t>() );
    ASSERT_EQ( 9, row.extract<int>() );

    ASSERT_TRUE( stmt.row() == nullptr );
}

static void NestedTemporaryStrings( Tests* T )
{
    const auto ctx = T->ml->getConn()->acquireReadContext();
    sqlite::Statement stmt{ "SELECT " + sqlite::Tools::placeholders( 5 ) };

    // Destroy the nested strings before reading the bound values back.
    {
        const std::vector<std::tuple<int64_t, std::vector<std::string>>> values{
            { 42, { std::string( 4096, 'a' ), "artist's song" } },
            { 43, { std::string( 4096, 'b' ) } },
        };
        stmt.execute( std::move( values ) );
    }

    auto row = stmt.row();
    ASSERT_TRUE( row != nullptr );
    ASSERT_EQ( 42, row.extract<int64_t>() );
    ASSERT_EQ( std::string( 4096, 'a' ), row.extract<std::string>() );
    ASSERT_EQ( "artist's song", row.extract<std::string>() );
    ASSERT_EQ( 43, row.extract<int64_t>() );
    ASSERT_EQ( std::string( 4096, 'b' ), row.extract<std::string>() );

    ASSERT_TRUE( stmt.row() == nullptr );
}

static void BindingErrors( Tests* T )
{
    const auto ctx = T->ml->getConn()->acquireReadContext();
    sqlite::Statement stmt{ "SELECT ?, ?" };
    const auto params = std::make_tuple( 1, std::vector<int>{ 2, 3 } );

    ASSERT_THROW( stmt.execute( params ), sqlite::errors::ColumnOutOfRange );
}

static void ParameterLimit( Tests* T )
{
    const auto ctx = T->ml->getConn()->acquireReadContext();

    struct RestoreLimit
    {
        sqlite3* handle;
        int previous;
        ~RestoreLimit() { sqlite3_limit( handle, SQLITE_LIMIT_VARIABLE_NUMBER, previous ); }
    };

    const RestoreLimit restore{ ctx.handle(), sqlite3_limit( ctx.handle(), SQLITE_LIMIT_VARIABLE_NUMBER, 8 ) };

    const auto req = "SELECT 123 WHERE ? IN (" + sqlite::Tools::placeholders( 5 ) + ") LIMIT ? OFFSET ?";
    sqlite::Statement stmt{ req };
    stmt.execute( 6, std::vector<int>{ 5, 6, 7, 8, 9 }, 1, 0 );

    auto row = stmt.row();
    ASSERT_TRUE( row != nullptr );
    ASSERT_EQ( 123, row.extract<int>() );

    ASSERT_TRUE( stmt.row() == nullptr );

    // Reserve room for both pagination parameters and the scalar before the list.
    const auto tooMany = "SELECT 123 WHERE ? IN (" + sqlite::Tools::placeholders( 6 ) + ") LIMIT ? OFFSET ?";
    ASSERT_THROW( sqlite::Statement{ tooMany }, sqlite::errors::GenericError );
}

int main( int ac, char** av )
{
    INIT_TESTS( Sqlite );
    ADD_TEST( SanitizePattern );
    ADD_TEST( RowAccess );
    ADD_TEST( EmptyRow );
    ADD_TEST( CachedStatementBindings );
    ADD_TEST( TemporaryStrings );
    ADD_TEST( ScalarAndLists );
    ADD_TEST( EmptyLists );
    ADD_TEST( NestedLists );
    ADD_TEST( NestedTemporaryStrings );
    ADD_TEST( BindingErrors );
    ADD_TEST( ParameterLimit );
    END_TESTS
}
