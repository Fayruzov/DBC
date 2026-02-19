//
// Created by user on 26.02.2025.
//

#ifndef ADB_MYSQLDBC_H
#define ADB_MYSQLDBC_H
#define USE_EXCLUSIVE_LOCK
#include <mysql.h>
#include <string>
#include <cstring>
#include "DBC.h"
//#define MEMORY_CHECK_COUNTER 1
class MySQLDBC : DBC {
public:
    MySQLDBC(std::string& host, std::string& user, std::string& passw, std::string& dbName, unsigned int& port){
        printf("MySQL constructor\n");
        this->host = std::move(host);
        this->user = std::move(user);
        this->passw = std::move(passw);
        this->dbName = std::move(dbName);
        this->port = port;
        ctx = mysql_init(ctx);
        _isInit = (ctx != NULL);
        _isOpen = false;
        PROVIDER = "MySQL";
        status = 0;
        for(auto i = 0UL; i < sizeof(result)/sizeof(result[0]); ++i) result[i] = nullptr;
        for(auto i = 0UL; i < sizeof(row)/sizeof(row[0]); ++i) row[i] = nullptr;
        #ifdef MEMORY_CHECK_COUNTER
        alloc = 0;
        free = 0;
        #endif
    }
    int open() override {
        unsigned int timeout = 3;
        //mysql_options(&m, MYSQL_OPT_COMPRESS, 0); // сжатие
        mysql_options(ctx, MYSQL_SET_CHARSET_NAME, "latin1");
        //mysql_options(&m, MYSQL_SET_CHARSET_NAME,  "utf8");
        mysql_options(ctx, MYSQL_OPT_CONNECT_TIMEOUT, (char*)&timeout);
        if(ctx && _isOpen) close();
        if(!_isInit){
            ctx = mysql_init(ctx);
            _isInit = (ctx != NULL);
            if(!_isInit) return -1;
        }

        MYSQL* p_ctx = mysql_real_connect(ctx, host.c_str(), user.c_str(), passw.c_str(), dbName.c_str(), port, NULL, 0);

        if (p_ctx == NULL) {
            _isOpen = false;
            return(-1);
        }
        else {
            _isOpen = true;
            ctx = p_ctx;
            return 0;
        }
    }
    int close() override {
        if(_isOpen) mysql_close(ctx);
        _isOpen = false;
        _isInit = false;
        return 0;
    }
    void getError(int& code, char*& msg) override {
        code = (int)mysql_errno(ctx);
        msg = (char*)mysql_error(ctx);
    }
    ~MySQLDBC() override {
        this->close();
        printf("MySQL destructor\n");
    }
    bool isInit() override {
        return this->_isInit;
    }
    bool isOpen() override {
        return this->_isOpen;
    }
    int executeCmd(char* cmd) override {
        if(_isOpen) return mysql_query(ctx, cmd);
        return -1;
    }
    int executeCmd(char* cmd, DBC::TableIndex index) override {
        if(_isOpen) {
            lastQuery[index].clear();
            lastQuery[index].append(cmd);
            status = mysql_query(ctx, cmd);
            if(status != 0) return -1;
            if(result[index] != nullptr) {
                mysql_free_result(result[index]);
                #ifdef MEMORY_CHECK_COUNTER
                free++;
                printf("FREE(%d) free from execute\n");
                #endif
            }

            result[index] = mysql_store_result(ctx);
            #ifdef MEMORY_CHECK_COUNTER
            ++alloc;
            printf("ALLOC: A(%d) F(%d)\n", alloc, free);
            #endif
            return 0;
        }
        else return -1;
    }
    int ResultIsNullOrEmpty(DBC::TableIndex index) override {
        if(result[index] == NULL) return 0;
        return result[index]->row_count;
    }
    int fetchRow(DBC::TableIndex index) override {
        row[index] = NULL;
        if(result[index] != NULL){
            row[index] = mysql_fetch_row(result[index]);
        }

        return (int)(row[index] != NULL);
    }
    int rowCount(DBC::TableIndex index) override {
        return result[index]->row_count;
    }
    int rowIsNullOrEmpty(DBC::TableIndex index) override {
        return (row[index] == NULL);
    }
    unsigned long lastInsertedID(DBC::TableIndex index, char* tableName) override{
        return (long)mysql_insert_id(ctx);
    }

    int freeResult(DBC::TableIndex index) override {
        mysql_free_result(result[index]);
        result[index] = nullptr;
        #ifdef MEMORY_CHECK_COUNTER
        ++free;
        printf("FREE: A(%d) F(%d)\n", alloc, free);
        #endif
        return 0;
    }

#ifdef USE_EXCLUSIVE_LOCK
    void exclusiveLock() override {}
    void exclusiveUnlock() override {}
#endif
private:
    bool _isInit;
    bool _isOpen;
    MYSQL* ctx;
    std::string host;
    std::string user;
    std::string passw;
    std::string dbName;
    unsigned int port;
    int status;
    MYSQL_RES* result[5];
    MYSQL_ROW row[5];
    std::string lastQuery[5];
    #ifdef MEMORY_CHECK_COUNTER
    size_t alloc = 0;
    size_t free = 0;
    #endif

    void getResultChar(char* dst, const DBC::TableIndex& index, const int& column, size_t maxLen) override {
        size_t len = 0;
        if(row[index][column] != NULL){
            len = std::strlen(row[index][column]);
            memcpy(dst, row[index][column], std::min(len, maxLen));
        }
        (len < maxLen) ? ((char*)dst)[len] = '\0' : ((char*)dst)[maxLen-1] = '\0';
    }
    bool getResultBool(const DBC::TableIndex& index, const int& column) override {
        return (row[index][column] != NULL) ? (bool)atoi(row[index][column]) : NULL;
    }
    short getResultShort(const DBC::TableIndex& index, const int& column) override {
        return (row[index][column] != NULL) ? (short)atoi(row[index][column]) : NULL;
    }
    unsigned short getResultUShort(const DBC::TableIndex& index, const int& column) override {
        return (unsigned short)atoi(row[index][column]);
    }
    int getResultInt(const DBC::TableIndex& index, const int& column) override {
        return (row[index][column] != NULL) ? atoi(row[index][column]) : NULL;
    }
    unsigned int getResultUInt(const DBC::TableIndex& index, const int& column) override {
        return (row[index][column] != NULL) ? (unsigned int)atoi(row[index][column]) : NULL;
    }
    float getResultFloat(const DBC::TableIndex& index, const int& column) override {
        return (row[index][column] != NULL) ? (float)atof(row[index][column]) : NULL;
    }
    double getResultDouble(const DBC::TableIndex& index, const int& column) override {
        return (row[index][column] != NULL) ? atof(row[index][column]) : NULL;
    }
    long getResultLong(const DBC::TableIndex& index, const int& column) override {
        return (row[index][column] != NULL) ? atol(row[index][column]) : NULL;
    }
    std::string getResultString(const DBC::TableIndex& index, const int& column) override {
        std::string s;
        if(row[index][column] != NULL) s = (row[index][column]);
        return s;
    }
};


#endif //ADB_MYSQLDBC_H
