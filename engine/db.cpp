#include "db.h"
#include <iostream>
#include <optional>

static std::optional<std::string> getText(sqlite3_stmt *stmt, int col)
{
    if (sqlite3_column_type(stmt, col) == SQLITE_NULL)
    {
        return std::nullopt;
    }
    auto p = reinterpret_cast<const char *>(sqlite3_column_text(stmt, col));
    return std::string(p, sqlite3_column_bytes(stmt, col));
}

Database::Database(std::string path)
{
    if (sqlite3_open_v2(path.c_str(), &db, SQLITE_OPEN_READWRITE, nullptr) != SQLITE_OK)
    {
        std::cerr << "Error opening database: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_close(db);
        db = nullptr;
        return;
    }
}

Database::~Database()
{
    sqlite3_close(db);
}

std::vector<Fields> Database::pullData()
{

    std::vector<Fields> rows;
    if (db == nullptr)
    {
        std::cerr << "Empty db object" << std::endl;
        return rows;
    }

    sqlite3_stmt *stmt;
    const char *sql =
        "SELECT cities.name, city_id, metric_type_id, category, normalized_value "
        "FROM city_metrics JOIN metric_types ON metric_type_id = metric_types.id JOIN cities ON city_id = cities.id";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK)
    {
        std::cerr << "Error preparing: " << sqlite3_errmsg(db) << std::endl;
        return rows;
    }

    int rc;
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW)
    {
        std::string city_name = getText(stmt, 0).value_or("null");
        int city_id = sqlite3_column_int(stmt, 1);
        int metric_type_id = sqlite3_column_int(stmt, 2);
        std::string category = getText(stmt, 3).value_or("null");
        double normalized_value;
        if (sqlite3_column_type(stmt, 4) != SQLITE_NULL)
        {
            normalized_value = sqlite3_column_double(stmt, 4);
        }
        else
        {
            std::cerr << "No normalized value found for city_id, metric_type_id: " << city_id << ", " << metric_type_id << std::endl;
            continue;
        }

        Fields row{city_name, city_id, metric_type_id, category, normalized_value};
        rows.push_back(row);
    }

    if (rc != SQLITE_DONE)
    {
        std::cerr << "Error reading row: " << sqlite3_errmsg(db) << std::endl;
    }

    sqlite3_finalize(stmt);
    return rows;
}

bool Database::writeScores(const std::vector<CityScore> &scores)
{
    char *errmsg = nullptr;
    if (sqlite3_exec(db, "BEGIN", nullptr, nullptr, &errmsg) != SQLITE_OK)
    {
        std::cerr << "Transaction BEGIN failed: " << errmsg << std::endl;
        sqlite3_free(errmsg);
        return false;
    }

    const char *delete_sql = "DELETE FROM city_scores; DELETE FROM city_category_scores";
    if (sqlite3_exec(db, delete_sql, nullptr, nullptr, &errmsg) != SQLITE_OK) {
        std::cerr << "Deletion failed: " << errmsg << std::endl;
        sqlite3_exec(db, "ROLLBACK;", nullptr, nullptr, &errmsg);
        sqlite3_free(errmsg);
        return false;
    }


    const char *insert_city = "INSERT INTO city_scores (city_id, total_score) VALUES (?, ?)";
    const char *insert_category = "INSERT INTO city_category_scores (city_id, category, score) VALUES (?, ?, ?)";

                           
    sqlite3_stmt *city_stmt = nullptr;
    if (sqlite3_prepare_v2(db, insert_city, -1, &city_stmt, nullptr) != SQLITE_OK)
    {
        std::cerr << "City prepare failed " << sqlite3_errmsg(db) << std::endl;
        sqlite3_exec(db, "ROLLBACK;", nullptr, nullptr, nullptr);
        return false;
    }
    
    sqlite3_stmt *category_stmt = nullptr;
    if (sqlite3_prepare_v2(db, insert_category, -1, &category_stmt, nullptr) != SQLITE_OK)
    {
        std::cerr << "Category prepare failed " << sqlite3_errmsg(db) << std::endl;
        sqlite3_finalize(city_stmt);
        sqlite3_exec(db, "ROLLBACK;", nullptr, nullptr, nullptr);
        return false;
    }

    bool success = true;
    for (const auto& city_score : scores) {
        if (!success) break;

        sqlite3_bind_int(city_stmt, 1, city_score.city_id);
        sqlite3_bind_double(city_stmt, 2, city_score.total_score);

        if (sqlite3_step(city_stmt) != SQLITE_DONE) {
            std::cerr << "City Score Write failed: " << sqlite3_errmsg(db) << std::endl;
            success = false;
            break;
        }

        sqlite3_reset(city_stmt);
        sqlite3_clear_bindings(city_stmt);

        for (const auto& [category, score] : city_score.category_scores) {
            sqlite3_bind_int(category_stmt, 1, city_score.city_id);
            sqlite3_bind_text(category_stmt, 2, category.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_double(category_stmt, 3, score);

            if (sqlite3_step(category_stmt) != SQLITE_DONE) {
                std::cerr << "Category Score Write failed: " << sqlite3_errmsg(db) << std::endl;
                success = false;
                break;
            }

            sqlite3_reset(category_stmt);
            sqlite3_clear_bindings(category_stmt);
        }
    }
    sqlite3_finalize(city_stmt);
    sqlite3_finalize(category_stmt);
    sqlite3_exec(db, success ? "COMMIT;" : "ROLLBACK;", nullptr, nullptr, nullptr);
    return success;
}
