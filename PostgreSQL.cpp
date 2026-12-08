#include <iostream>
#include <pqxx/pqxx>
#include <string>
#include <windows.h>
#include <clocale>
#include <vector>
#include <optional>  

class ClientManager {
public:
    explicit ClientManager(const std::string& connection_string) : connection_(connection_string) {}

    void init_db() {
        pqxx::work tx(connection_);

        tx.exec(
            "CREATE TABLE IF NOT EXISTS clients ("
            "  id SERIAL PRIMARY KEY,"
            "  first_name TEXT NOT NULL,"
            "  last_name  TEXT NOT NULL,"
            "  email      TEXT NOT NULL UNIQUE"
            ");"
        );

        tx.exec(
            "CREATE TABLE IF NOT EXISTS phones ("
            "  id SERIAL PRIMARY KEY,"
            "  client_id INTEGER NOT NULL REFERENCES clients(id) ON DELETE CASCADE,"
            "  phone TEXT NOT NULL UNIQUE"
            ");"
        );
        tx.commit();
    }

    int add_client(const std::string& first_name,
        const std::string& last_name,
        const std::string& email) {
        pqxx::work tx(connection_);

        int id = tx.query_value<int>(
            "INSERT INTO clients (first_name, last_name, email) "
            "VALUES ($1, $2, $3) RETURNING id;",
            pqxx::params{ first_name, last_name, email });
        tx.commit();
        return id;
    }

    void add_phone(int client_id, const std::string& phone) {
        pqxx::work tx(connection_);

        tx.exec(
            "INSERT INTO phones (client_id, phone) VALUES ($1, $2);",
            pqxx::params{ client_id, phone });

        tx.commit();
    }

    void update_client(int client_id,
        std::optional<std::string> first_name,
        std::optional<std::string> last_name,
        std::optional<std::string> email) {
        pqxx::work tx(connection_);

        if (first_name) {
            tx.exec("UPDATE clients SET first_name = $1 WHERE id = $2;",
            pqxx::params{ first_name, client_id });
        }
        if (last_name) {
            tx.exec("UPDATE clients SET last_name = $1 WHERE id = $2;",
            pqxx::params{ last_name, client_id });
        }
        if (email) {
            tx.exec("UPDATE clients SET email = $1 WHERE id = $2;",
            pqxx::params{ email, client_id });
        }
        tx.commit();
    }

    void delete_phone(const std::string& phone) {
        pqxx::work tx(connection_);
        tx.exec("DELETE FROM phones WHERE phone = $1;", pqxx::params{ phone });
        tx.commit();
    }

    void delete_client(int client_id) {
        pqxx::work tx(connection_);
        tx.exec("DELETE FROM clients WHERE id = $1;", pqxx::params{ client_id });
        tx.commit();
    }

    std::vector<std::string> find_clients(const std::string& first_name,
        const std::string& last_name,
        const std::string& email,
        const std::string& phone) {
        pqxx::work tx(connection_);

        auto rows = tx.query<int, std::string, std::string, std::string>(
            "SELECT DISTINCT c.id, c.first_name, c.last_name, c.email "
            "FROM clients c "
            "LEFT JOIN phones p ON p.client_id = c.id "
            "WHERE ($1 = '' OR c.first_name = $1) "
            "  AND ($2 = '' OR c.last_name  = $2) "
            "  AND ($3 = '' OR c.email      = $3) "
            "  AND ($4 = '' OR p.phone      = $4);",
            pqxx::params{ first_name, last_name, email, phone });

        std::vector<std::string> result;
        for (const auto& [id, fn, ln, mail] : rows) {
            result.push_back("id=" + std::to_string(id) +
                " | " + fn + " " + ln + " | " + mail);
        }
        return result;
    }

    void print_client(int client_id) {
        pqxx::work tx(connection_);

        auto client_rows = tx.query<std::string, std::string, std::string>(
            "SELECT first_name, last_name, email FROM clients WHERE id = $1;",
            pqxx::params{ client_id });

        if (client_rows.begin() == client_rows.end()) {
            std::cout << "Клиент id=" << client_id << " не найден.\n";
            return;
        }
        const auto& [fn, ln, mail] = *client_rows.begin();
        std::cout << "Клиент id=" << client_id << ": "
        << fn << " " << ln << " <" << mail << ">\n";

        auto phone_rows = tx.query<std::string>(
            "SELECT phone FROM phones WHERE client_id = $1;",
            pqxx::params{ client_id });

        if (phone_rows.begin() == phone_rows.end()) {
            std::cout << "  Телефонов нет.\n";
        }
        else {
            for (const auto& [ph] : phone_rows) {
                std::cout << "  тел.: " << ph << "\n";
            }
        }
    }

private:
    pqxx::connection connection_;
};

int main() {
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
    try {
        ClientManager manager("host=localhost port=5432 dbname=postgres user=postgres password=Aa123123");

        manager.init_db();

        int ivan_id = manager.add_client("Иван", "Иванов", "ivanov@mail.ru");
        int petr_id = manager.add_client("Пётр", "Петров", "petrov@mail.ru");
        int anna_id = manager.add_client("Анна", "Анновна", "anna@mail.ru");

        std::cout << "Созданы клиенты с id: "
        << ivan_id << ", " << petr_id << ", " << anna_id << "\n\n";

        manager.add_phone(ivan_id, "+78001111111");
        manager.add_phone(ivan_id, "+78002222222");
        manager.add_phone(petr_id, "+78003333333");

        std::cout << "Иван после добавления телефонов";
        manager.print_client(ivan_id);
      
        manager.update_client(ivan_id,
            std::nullopt,
            std::string("Смирнов"),
            std::nullopt);

        std::cout << "Иван после смены фамилии" << std::endl;
        manager.print_client(ivan_id);
    
        std::cout << "Поиск по фамилии Смирнов" << std::endl;
        for (const auto& s : manager.find_clients("", "Смирнов", "", "")) {
            std::cout << s << std::endl;
        }
     
        std::cout << "Поиск по телефону +78003333333" << std::endl;
        for (const auto& s : manager.find_clients("", "", "", "+78003333333")) {
            std::cout << s << std::endl;
        }

        std::cout << "Поиск по email anna@mail.ru" << std::endl;
        for (const auto& s : manager.find_clients("", "", "anna@mail.ru", "")) {
            std::cout << s << std::endl;
        }
       
        manager.delete_phone("+78002222222");
        std::cout << "Иван после удаления одного телефона" << std::endl;
        manager.print_client(ivan_id);
    
        manager.delete_client(petr_id);
        std::cout << "Поиск по удалённому Петру (пусто)" << std::endl;
        for (const auto& s : manager.find_clients("Пётр", "", "", "")) {
            std::cout << s << std::endl;
        }
        std::cout << "(пусто — клиент удалён)" << std::endl;

    }
    catch (const std::exception& e) {
        std::cerr << "Ошибка: " << e.what() << std::endl;
        std::cin.get();
        return 1;
    }
    return 0;
}