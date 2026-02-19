//
// Created by user on 26.02.2025.
//

#ifndef ADB_DBFACTORY_H
#define ADB_DBFACTORY_H
#include <algorithm>
#include "MySQLDBC.h"
#include "SQLiteDBC.h"
class DBFactory {
public:
    // нужно прочитать конфиг и создать необходимый экземпляр
    static DBC* createEntity(std::string &provider, std::string host, std::string user, std::string passw, std::string dbName, unsigned int port){
        std::transform(provider.begin(), provider.end(), provider.begin(), [](unsigned char c){ return std::tolower(c); });
        if(provider == "mysql") {
            return (DBC*)(new MySQLDBC(host, user, passw, dbName, port));
        }
        else if(provider == "sqlite") {
            return (DBC*)(new SQLiteDBC(dbName.c_str()));
        }
        else return nullptr;
    }
};

#endif //ADB_DBFACTORY_H
