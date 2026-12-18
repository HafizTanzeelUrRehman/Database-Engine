#include "Catalog/Catalog.h"
#include "Catalog/DatabaseManager.h"
#include "Server/HttpServer.h"
#include "Auth/AuthManager.h"
#include <iostream>
#include <filesystem>

using namespace std;

int main(int argc, char* argv[]) {
    
    
    int port = 8080;
    if (argc > 1) {
        port = atoi(argv[1]);
    }

    string data_dir = "data";
    if (!filesystem::exists(data_dir)) {
        if (filesystem::exists("backend/data")) {
            data_dir = "backend/data";
        } else if (filesystem::exists("../backend/data")) {
            data_dir = "../backend/data";
        } else if (filesystem::exists("../data")) {
            data_dir = "../data";
        } else {
            filesystem::create_directories(data_dir);
        }
    }

    string static_dir = "public";
    if (filesystem::exists("frontend/dist")) {
        static_dir = "frontend/dist";
    } else if (filesystem::exists("../frontend/dist")) {
        static_dir = "../frontend/dist";
    } else if (filesystem::exists("public")) {
        static_dir = "public";
    } else if (filesystem::exists("../public")) {
        static_dir = "../public";
    } else if (filesystem::exists("backend/public")) {
        static_dir = "backend/public";
    }

    cout << "=====================================================" << endl;
    cout << "  Starting Custom Relational Database Engine...      " << endl;
    cout << "  Data Directory:   " << data_dir << endl;
    cout << "  Static Directory: " << static_dir << endl;
    cout << "=====================================================" << endl;

    DatabaseManager db_manager(data_dir);
    cout << "[Engine] Initialized multi-schema engine with active schema: '" 
         << db_manager.get_active_schema() << "'." << endl;

    Auth::AuthManager auth_manager(data_dir + "/auth.json");
    if (auth_manager.is_setup_required()) {
        cout << "[Engine Auth] First-time setup required: No users found. Root setup endpoint ready." << endl;
    } else {
        cout << "[Engine Auth] Authentication system active (" << auth_manager.user_count() << " registered user(s))." << endl;
    }

    HttpServer server(port, &db_manager, static_dir, &auth_manager);
    server.start();

    return 0;
}
