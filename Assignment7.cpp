/*
============================================================================
Name            : EECS 348 Assignment 7
Author          : Kaden Shepherd
Description     : Object-oriented C++ application that connects to MySQL,
                  recreates the five Assignment 7 tables with a 7 suffix,
                  loads the supplied SQL files, and runs the required queries.
Inputs          : MySQL host, username, password, database, optional port,
                  and SQL files in the Assignment7_SQL_tables directory.
Output          : Numbered query descriptions, formatted query results,
                  database status messages, and errors when operations fail.
Collaborators   : Copilot integrated in VSCode
Other Sources   : Gemini-generated starter implementation, Assignment 7
                  instructions, and supplied SQL files.
Revision Date   : December 1, 2026
Revisions       : Updated the program for Assignment 7 and added explanatory
                  comments for its classes, database operations, and queries.
============================================================================
*/



#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <regex>
#include <sstream>
#include <string>
#include <vector>
#include <mysql/mysql.h>

// Owns the MySQL connection and the connection settings used to open it.
class MySQLConnection {
private:
    // Connection handle is initialized by connect() and closed by disconnect().
    MYSQL* conn;
    std::string host;
    std::string user;
    std::string password;
    std::string database;
    unsigned int port;

public:
    // Store connection settings; the connection is opened explicitly by connect().
    MySQLConnection(const std::string& h,
                    const std::string& u,
                    const std::string& p,
                    const std::string& db,
                    unsigned int pt = 3306)
        : conn(nullptr), host(h), user(u), password(p), database(db), port(pt) {}

    // Ensure the MySQL handle is released when the connection object is destroyed.
    ~MySQLConnection() {
        disconnect();
    }

    // Initialize the C API handle and connect to the requested database.
    bool connect() {
        conn = mysql_init(nullptr);
        if (!conn) {
            std::cerr << "Failed to initialize MySQL handle.\n";
            return false;
        }

        if (!mysql_real_connect(conn,
                                host.c_str(),
                                user.c_str(),
                                password.c_str(),
                                database.c_str(),
                                port,
                                nullptr,
                                0)) {
            std::cerr << "MySQL connection error: " << mysql_error(conn) << "\n";
            disconnect();
            return false;
        }
        return true;
    }

    // Close an open connection; safe to call when already disconnected.
    void disconnect() {
        if (conn) {
            mysql_close(conn);
            conn = nullptr;
        }
    }

    // Provide the native handle to the query runner.
    MYSQL* getHandle() const {
        return conn;
    }
};

// Loads the assignment data, executes the required SQL, and formats result sets.
class Assignment7Runner {
private:
    // Reuse the application's connection and remember where the SQL files live.
    MySQLConnection& db;
    std::string sqlDir;

    // Print a MySQL result set as an ASCII table, sizing columns to fit the data.
    void printTable(MYSQL_RES* res) const {
        if (!res) {
            std::cout << "(No result set returned)\n\n";
            return;
        }

        unsigned int numFields = mysql_num_fields(res);
        MYSQL_FIELD* fields = mysql_fetch_fields(res);
        std::vector<size_t> widths(numFields, 0);
        std::vector<std::vector<std::string>> rows;

        // Start each column width at its heading length.
        for (unsigned int i = 0; i < numFields; ++i) {
            widths[i] = fields[i].name ? std::strlen(fields[i].name) : 0;
        }

        // Buffer the rows so widths can also account for the longest cell value.
        MYSQL_ROW row;
        while ((row = mysql_fetch_row(res))) {
            unsigned long* lengths = mysql_fetch_lengths(res);
            std::vector<std::string> currentRow(numFields);
            for (unsigned int i = 0; i < numFields; ++i) {
                currentRow[i] = row[i] ? std::string(row[i], lengths[i]) : "NULL";
                if (currentRow[i].size() > widths[i]) {
                    widths[i] = currentRow[i].size();
                }
            }
            rows.push_back(currentRow);
        }

        // Use the calculated widths to print the headings, rows, and borders.
        auto printBorder = [&]() {
            for (unsigned int i = 0; i < numFields; ++i) {
                std::cout << "+" << std::string(widths[i] + 2, '-');
            }
            std::cout << "+\n";
        };

        printBorder();
        for (unsigned int i = 0; i < numFields; ++i) {
            std::cout << "| " << std::left << std::setw(static_cast<int>(widths[i]))
                      << (fields[i].name ? fields[i].name : "") << " ";
        }
        std::cout << "|\n";
        printBorder();

        for (const auto& r : rows) {
            for (unsigned int i = 0; i < numFields; ++i) {
                std::cout << "| " << std::left << std::setw(static_cast<int>(widths[i]))
                          << r[i] << " ";
            }
            std::cout << "|\n";
        }
        printBorder();
        std::cout << "\n";
    }

    // Execute a statement that does not need a result set and report SQL errors.
    bool executeStatement(const std::string& sql) const {
        MYSQL* handle = db.getHandle();
        if (mysql_query(handle, sql.c_str()) != 0) {
            std::cerr << "SQL Error: " << mysql_error(handle)
                      << "\nQuery: " << sql << "\n\n";
            return false;
        }
        return true;
    }

    // Insert Alice Smith with bound parameters rather than embedding values in SQL.
    bool insertAliceSmith() const {
        MYSQL* handle = db.getHandle();
        MYSQL_STMT* stmt = mysql_stmt_init(handle);
        if (!stmt) {
            std::cerr << "Prepared statement error: " << mysql_error(handle) << "\n";
            return false;
        }

        const char* sql =
            "INSERT INTO Student7 "
            "(StdNo, StdFirstName, StdLastName, StdCity, StdState, StdZip, "
            "StdMajor, StdClass, StdGPA) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)";
        if (mysql_stmt_prepare(stmt, sql, static_cast<unsigned long>(std::strlen(sql))) != 0) {
            std::cerr << "Prepared statement error: " << mysql_stmt_error(stmt) << "\n";
            mysql_stmt_close(stmt);
            return false;
        }

        MYSQL_BIND bind[9];
        std::memset(bind, 0, sizeof(bind));
        unsigned long lengths[9];

        const char* values[8] = {
            "888-88-8888", "ALICE", "SMITH", "TOPEKA", "KS",
            "66610-1234", "CS", "JR"
        };
        for (int i = 0; i < 8; ++i) {
            lengths[i] = static_cast<unsigned long>(std::strlen(values[i]));
            bind[i].buffer_type = MYSQL_TYPE_STRING;
            bind[i].buffer = const_cast<char*>(values[i]);
            bind[i].length = &lengths[i];
        }

        double gpa = 3.85;
        bind[8].buffer_type = MYSQL_TYPE_DOUBLE;
        bind[8].buffer = &gpa;

        bool success = true;
        if (mysql_stmt_bind_param(stmt, bind) != 0) {
            std::cerr << "Prepared statement bind error: " << mysql_stmt_error(stmt) << "\n";
            success = false;
        } else if (mysql_stmt_execute(stmt) != 0) {
            std::cerr << "Prepared statement execute error: " << mysql_stmt_error(stmt) << "\n";
            success = false;
        }
        mysql_stmt_close(stmt);
        return success;
    }

    // Update Bob Norbert's address using bound parameters.
    bool updateBobNorbert() const {
        MYSQL* handle = db.getHandle();
        MYSQL_STMT* stmt = mysql_stmt_init(handle);
        if (!stmt) {
            std::cerr << "Prepared statement error: " << mysql_error(handle) << "\n";
            return false;
        }

        const char* sql =
            "UPDATE Student7 SET StdCity = ?, StdState = ?, StdZip = ? "
            "WHERE StdFirstName = ? AND StdLastName = ?";
        if (mysql_stmt_prepare(stmt, sql, static_cast<unsigned long>(std::strlen(sql))) != 0) {
            std::cerr << "Prepared statement error: " << mysql_stmt_error(stmt) << "\n";
            mysql_stmt_close(stmt);
            return false;
        }

        MYSQL_BIND bind[5];
        std::memset(bind, 0, sizeof(bind));
        unsigned long lengths[5];
        const char* values[5] = {
            "Overland Park", "KS", "66204", "BOB", "NORBERT"
        };
        for (int i = 0; i < 5; ++i) {
            lengths[i] = static_cast<unsigned long>(std::strlen(values[i]));
            bind[i].buffer_type = MYSQL_TYPE_STRING;
            bind[i].buffer = const_cast<char*>(values[i]);
            bind[i].length = &lengths[i];
        }

        bool success = true;
        if (mysql_stmt_bind_param(stmt, bind) != 0) {
            std::cerr << "Prepared statement bind error: " << mysql_stmt_error(stmt) << "\n";
            success = false;
        } else if (mysql_stmt_execute(stmt) != 0) {
            std::cerr << "Prepared statement execute error: " << mysql_stmt_error(stmt) << "\n";
            success = false;
        } else {
            my_ulonglong affected = mysql_stmt_affected_rows(stmt);
            std::cout << "Affected rows: " << affected << "\n";
        }
        mysql_stmt_close(stmt);
        return success;
    }

    // Read a supplied SQL file, suffix its table names, and execute each statement.
    bool executeSqlFileWithSuffix(const std::string& filePath) const {
        std::ifstream file(filePath);
        if (!file.is_open()) {
            std::cerr << "Failed to open SQL file: " << filePath << "\n";
            return false;
        }

        std::stringstream buffer;
        buffer << file.rdbuf();
        std::string content = buffer.str();

        // Keep the supplied files unchanged while targeting Assignment 7 tables.
        content = std::regex_replace(content, std::regex("\\bStudent\\b", std::regex::icase), "Student7");
        content = std::regex_replace(content, std::regex("\\bFaculty\\b", std::regex::icase), "Faculty7");
        content = std::regex_replace(content, std::regex("\\bCourse\\b", std::regex::icase), "Course7");
        content = std::regex_replace(content, std::regex("\\bOffering\\b", std::regex::icase), "Offering7");
        content = std::regex_replace(content, std::regex("\\bEnrollment\\b", std::regex::icase), "Enrollment7");

        std::stringstream stmtStream(content);
        std::string statement;
        bool success = true;
        // The provided files separate SQL commands with semicolons.
        while (std::getline(stmtStream, statement, ';')) {
            size_t first = statement.find_first_not_of(" \t\r\n");
            if (first == std::string::npos) continue;
            size_t last = statement.find_last_not_of(" \t\r\n");
            std::string trimmed = statement.substr(first, last - first + 1);
            if (!trimmed.empty()) {
                if (!executeStatement(trimmed)) {
                    success = false;
                }
            }
        }
        return success;
    }

    // Run a SELECT query, print its number and description, and display its rows.
    bool runSelectQuery(int queryNum, const std::string& description, const std::string& sql) const {
        std::cout << queryNum << ". " << description << "\n";
        MYSQL* handle = db.getHandle();
        if (mysql_query(handle, sql.c_str()) != 0) {
            std::cerr << "SQL Error: " << mysql_error(handle)
                      << "\nQuery: " << sql << "\n\n";
            return false;
        }
        MYSQL_RES* res = mysql_store_result(handle);
        if (res) {
            printTable(res);
            mysql_free_result(res);
        } else if (mysql_field_count(handle) == 0) {
            std::cout << "Affected rows: " << mysql_affected_rows(handle) << "\n\n";
        } else {
            std::cerr << "Result error: " << mysql_error(handle)
                      << "\nQuery: " << sql << "\n\n";
            return false;
        }
        return true;
    }

public:
    // Use the default assignment data directory unless another path is supplied.
    explicit Assignment7Runner(MySQLConnection& connection,
                               const std::string& directory = "Assignment7_SQL_tables")
        : db(connection), sqlDir(directory) {}

    // Recreate only the suffixed tables, then load their original assignment data.
    bool createTables() const {
        bool success = true;
        // Drop dependent tables first so reruns start from a clean state.
        success = executeStatement("DROP TABLE IF EXISTS Enrollment7") && success;
        success = executeStatement("DROP TABLE IF EXISTS Offering7") && success;
        success = executeStatement("DROP TABLE IF EXISTS Student7") && success;
        success = executeStatement("DROP TABLE IF EXISTS Faculty7") && success;
        success = executeStatement("DROP TABLE IF EXISTS Course7") && success;

        if (!success) {
            return false;
        }

        success = executeSqlFileWithSuffix(sqlDir + "/student.SQL") && success;
        success = executeSqlFileWithSuffix(sqlDir + "/faculty.SQL") && success;
        success = executeSqlFileWithSuffix(sqlDir + "/course.SQL") && success;
        success = executeSqlFileWithSuffix(sqlDir + "/offering.SQL") && success;
        success = executeSqlFileWithSuffix(sqlDir + "/enrollment.SQL") && success;
        return success;
    }

    // Execute Assignment 7 queries 1-9 and 11, plus the insert and update tasks.
    bool runAllQueries() const {
        bool success = true;
        // Query 1: retrieve all IS-major students.
        success = runSelectQuery(
            1,
            "Retrieve all student information for those whose major is 'IS' from the Student table.",
            "SELECT * FROM Student7 WHERE StdMajor = 'IS'"
        ) && success;

        // Query 2: count distinct course offerings for each student.
        success = runSelectQuery(
            2,
            "Retrieve the student numbers (StdNo) of students who have enrolled in more than two courses from the Enrollment table.",
            "SELECT StdNo FROM Enrollment7 GROUP BY StdNo HAVING COUNT(DISTINCT OfferNo) > 2"
        ) && success;

        // Query 3: include faculty hired in 2010 or earlier.
        success = runSelectQuery(
            3,
            "List the first and last names of all professors from the Faculty table who have been employed for more than 15 years as of 2025, including those hired in 2010 or earlier.",
            "SELECT FacFirstName, FacLastName FROM Faculty7 WHERE FacHireDate <= '2010-12-31'"
        ) && success;

        // Query 4: list courses with an offering in Summer 2020.
        success = runSelectQuery(
            4,
            "Retrieve all course numbers from the Offering table that were offered in Summer 2020.",
            "SELECT DISTINCT CourseNo FROM Offering7 WHERE OffTerm = 'Summer' AND OffYear = 2020"
        ) && success;

        // Query 5: match the ZIP-code prefix, including ZIP+4 values.
        success = runSelectQuery(
            5,
            "List the first and last names of all professors from the Faculty table who live in Zip code 98114.",
            "SELECT FacFirstName, FacLastName FROM Faculty7 WHERE FacZipCode LIKE '98114%'"
        ) && success;

        // Query 6: find the greatest GPA below the maximum GPA.
        success = runSelectQuery(
            6,
            "Retrieve the second-highest GPA from the Student table.",
            "SELECT MAX(StdGPA) AS SecondHighestGPA FROM Student7 "
            "WHERE StdGPA < (SELECT MAX(StdGPA) FROM Student7)"
        ) && success;

        // Query 7: match people by first and last name in both tables.
        success = runSelectQuery(
            7,
            "Retrieve the first and last names of individuals who appear in both the Student and Faculty tables.",
            "SELECT s.StdFirstName AS FirstName, s.StdLastName AS LastName "
            "FROM Student7 s INNER JOIN Faculty7 f "
            "ON s.StdFirstName = f.FacFirstName AND s.StdLastName = f.FacLastName"
        ) && success;

        // Query 8: LEFT JOIN keeps students who have no enrollment rows.
        success = runSelectQuery(
            8,
            "Retrieve the student number (StdNo), first and last names, and the number of selected courses from the Student and Enrollment tables.",
            "SELECT s.StdNo, s.StdFirstName, s.StdLastName, COUNT(e.OfferNo) AS CourseCount "
            "FROM Student7 s LEFT JOIN Enrollment7 e ON s.StdNo = e.StdNo "
            "GROUP BY s.StdNo, s.StdFirstName, s.StdLastName"
        ) && success;

        // Query 9: sort faculty by salary and return the top three.
        success = runSelectQuery(
            9,
            "Retrieve the first and last names of professors, along with their salaries, for the top three highest-paid professors from the Faculty table.",
            "SELECT FacFirstName, FacLastName, FacSalary "
            "FROM Faculty7 ORDER BY FacSalary DESC LIMIT 3"
        ) && success;

        // Query 10: insert Alice, then display the full updated student table.
        std::cout << "10. Insert a junior CS student named ALICE SMITH from TOPEKA, KS, "
                  << "Zip 66610-1234, with student number 888-88-8888 and a GPA of 3.85 "
                  << "into the Student table. Then display the updated table using SELECT * FROM Student.\n";
        success = insertAliceSmith() && success;
        success = runSelectQuery(10, "Updated Student7 table after inserting ALICE SMITH:", "SELECT * FROM Student7") && success;

        // Query 11: keep students for whom no matching enrollment exists.
        success = runSelectQuery(
            11,
            "Retrieve all student information from the Student table for students who do not have any enrollment records in the Enrollment table.",
            "SELECT s.* FROM Student7 s LEFT JOIN Enrollment7 e ON s.StdNo = e.StdNo WHERE e.StdNo IS NULL"
        ) && success;

        // Query 12: update Bob's address, then display the full student table.
        std::cout << "12. Student BOB NORBERT has moved to Overland Park, Kansas (KS). "
                  << "Update the StdCity and StdZip fields in the Student table to reflect "
                  << "this change, and then display the updated table using SELECT * FROM Student.\n";
        success = updateBobNorbert() && success;
        success = runSelectQuery(12, "Updated Student7 table after BOB NORBERT move:", "SELECT * FROM Student7") && success;
        return success;
    }
};

// Coordinates the connection and runner for one complete application run.
class Assignment7Application {
private:
    MySQLConnection connection;
    Assignment7Runner runner;

public:
    // Pass the connection settings and optional location of the SQL files.
    Assignment7Application(const std::string& host,
                           const std::string& user,
                           const std::string& password,
                           const std::string& database,
                           unsigned int port = 3306,
                           const std::string& directory = "Assignment7_SQL_tables")
        : connection(host, user, password, database, port),
          runner(connection, directory) {}

    // Connect, reset/load tables, run the assignment, and report overall success.
    int run() {
        if (!connection.connect()) {
            return 1;
        }
        if (!runner.createTables()) {
            std::cerr << "One or more table setup operations failed.\n";
            connection.disconnect();
            return 1;
        }
        if (!runner.runAllQueries()) {
            std::cerr << "One or more Assignment 7 queries or updates failed.\n";
            connection.disconnect();
            return 1;
        }
        connection.disconnect();
        return 0;
    }
};

// Read connection settings from command-line arguments and start the application.
int main(int argc, char* argv[]) {
    // Defaults are provided for local host, root user, and the standard MySQL port.
    const std::string host = argc > 1 ? argv[1] : "localhost";
    const std::string user = argc > 2 ? argv[2] : "root";
    const std::string password = argc > 3 ? argv[3] : "";
    const std::string database = argc > 4 ? argv[4] : "";
    const unsigned int port = argc > 5 ? static_cast<unsigned int>(std::stoul(argv[5])) : 3306;

    // A database name is required; report the expected argument order if omitted.
    if (database.empty()) {
        std::cerr << "Usage: Assignment7 [host] [user] [password] [database] [port]\n";
        return 1;
    }

    // Constructing and running the application keeps database work inside objects.
    Assignment7Application app(host, user, password, database, port);
    return app.run();
}