//
// Created by user on 25.02.2025.
//
#ifndef ADB_SQLITEDBC_H
#define ADB_SQLITEDBC_H
#define USE_EXCLUSIVE_LOCK
//#include <sqlite3ext.h>
#include "sqlite3.h"

#include <string>
#include <sys/mman.h>
#include <sys/stat.h>        /* For mode constants */
#include <fcntl.h>           /* For O_* constants */
#include <unistd.h>
#include <iostream>
#include <pthread.h>
#include "DBC.h"
// USED COMPILE OPTIONS (sudo CFLAGS="-DSQLITE_ENABLE_COLUMN_METADATA=1 -DSQLITE_OMIT_SHARED_CACHE -DSQLITE_ENABLE_UNLOCK_NOTIFY" ./configure)
// DSQLITE_ENABLE_UNLOCK_NOTIFY - https://www.sqlite.org/compile.html#enable_unlock_notify
// https://www.sqlite.org/cintro.html
class SQLiteDBC : DBC {
private:
    bool _isOpen;
    bool _isInit;
    int status;
    std::string fileName;
    //sqlite3 → The database ctx object. Created by sqlite3_open() and destroyed by sqlite3_close().
    sqlite3* ctx;
    sqlite3_stmt* compiledStatement[5];
    const char* pzTail[5];
    /// SHARED MUTEX
    pthread_rwlock_t* p_rwlock;
    std::string shmemPath;
    int shmemSocket;
    /// end SHARED MUTEX


    void getResultChar(char* dst, const DBC::TableIndex& index, const int& column, size_t maxLen) override {
        const unsigned char* pStr = sqlite3_column_text(compiledStatement[index], column);
        if(pStr == NULL){
            dst[0] = '\0';
        }
        else {
            auto len = std::strlen((char*)pStr);
            memcpy(dst, pStr, std::min(len, maxLen));
            (len < maxLen) ? ((char*)dst)[len] = '\0' : ((char*)dst)[maxLen-1] = '\0';
        }
    }
    bool getResultBool(const DBC::TableIndex& index, const int& column) override {
        return (bool)sqlite3_column_int(compiledStatement[index], column);
    }
    short getResultShort(const DBC::TableIndex& index, const int& column) override {
        return (short)sqlite3_column_int(compiledStatement[index], column);
    }
    unsigned short getResultUShort(const DBC::TableIndex& index, const int& column) override {
        return (unsigned short)sqlite3_column_int(compiledStatement[index], column);
    }
    int getResultInt(const DBC::TableIndex& index, const int& column) override {
        return sqlite3_column_int(compiledStatement[index], column);
    }
    unsigned int getResultUInt(const DBC::TableIndex& index, const int& column) override {
        return (unsigned int)sqlite3_column_int(compiledStatement[index], column);
    }
    float getResultFloat(const DBC::TableIndex& index, const int& column) override {
        return (float)sqlite3_column_double(compiledStatement[index], column);
    }
    double getResultDouble(const DBC::TableIndex& index, const int& column) override {
        return sqlite3_column_double(compiledStatement[index], column);
    }
    long getResultLong(const DBC::TableIndex& index, const int& column) override {
        return (long)sqlite3_column_int(compiledStatement[index], column);
    }
    std::string getResultString(const DBC::TableIndex& index, const int& column) override {
        std::string s((const char*)sqlite3_column_text(compiledStatement[index], column));
        return s;
    }
public:
    explicit SQLiteDBC(const char* fileName) {
        this->fileName.clear();
        this->fileName.append(fileName);
        status = 0;
        ctx = nullptr;
        _isInit = true;
        _isOpen = false;
        PROVIDER = "SQLite";
        p_rwlock = nullptr;
        for(auto i = 0UL; i < sizeof(compiledStatement)/ sizeof(compiledStatement[0]); ++i) compiledStatement[i] = nullptr;
        /// RWLOCK INIT
        shmemPath.clear();
        //auto what  = //this->fileName.compare(0, 1, "/");
        std::string s ("/");
        int tail = -1;  /// переменная должна быть проинициализирована до использования, если std::string::find_last_of(...) не изменит значение, в результате будет UB
        tail = this->fileName.find_last_of('/');
        // HINT: set "shmemPath" like "/PATH" -> in case "/sqlite3/dataBase.db" "shmemPath" set to "/dataBase.db"
        (tail >= 0) ? shmemPath.append(this->fileName.substr(tail)) : shmemPath.append("/"+this->fileName);
        shm_unlink(shmemPath.c_str());
        shmemSocket = shm_open(shmemPath.c_str(), O_RDWR | O_CREAT, 0777); // /dev/shm/*

        if(shmemSocket != -1){
            if(ftruncate(shmemSocket, sizeof(this->p_rwlock)) == -1) {
                ::close(shmemSocket);
                shm_unlink(shmemPath.c_str());
                _isInit = false;
            }
            else {
                p_rwlock = (pthread_rwlock_t*)mmap(0, sizeof(pthread_rwlock_t), PROT_READ | PROT_WRITE, MAP_SHARED, shmemSocket, 0);
                if(p_rwlock == MAP_FAILED){
                    ::close(shmemSocket);
                    shm_unlink(shmemPath.c_str());
                    _isInit = false;
                }
                else {
                    p_rwlock = new pthread_rwlock_t;
                    pthread_rwlock_init(p_rwlock, NULL);
                }
            }
        }
    }
    ~SQLiteDBC() override {
        if(_isOpen){
            for(auto i = 0UL; i < sizeof(this->compiledStatement) / sizeof(this->compiledStatement[0]); ++i) {
                if(this->compiledStatement[i] != nullptr) {
                    sqlite3_finalize(this->compiledStatement[i]);
                    this->compiledStatement[i] = nullptr;
                }
            }
            this->close();
        }
        if(p_rwlock != nullptr) delete p_rwlock;
        if(shmemSocket != -1) {
            ::close(shmemSocket);
            shm_unlink(shmemPath.c_str());
        }
    }
    int open() override {
        status = sqlite3_open(fileName.c_str(), &ctx);
        switch (status) {
            case SQLITE_OK:
                _isOpen = true;
                break;
            default:
                sqlite3_close(ctx);
                ctx = NULL;
                _isOpen = false;
                break;
        }
        return status;
    }
    int close() override {
        if(_isOpen) {
            #ifdef USE_EXCLUSIVE_LOCK
            status = sqlite3_close(ctx);
            #else
            pthread_rwlock_wrlock(p_rwlock);
            status = sqlite3_close(ctx);
            pthread_rwlock_unlock(p_rwlock);
            #endif
            switch (status) {
                case SQLITE_BUSY:
                    //data still processing, ctx marked as zombie
                    break;
                case SQLITE_OK:
                    ctx = NULL;
                    _isOpen = false;
                    break;
                default:
                    break;
            }
            return status;
        }
        else {
            _isOpen = false;
            return -1;
        }
    }
    void getError(int& code, char*& msg) override {
        if(ctx) {
            #ifdef USE_EXCLUSIVE_LOCK
            code = sqlite3_errcode(ctx);
            msg = (char*)sqlite3_errmsg(ctx);
            #else
            pthread_rwlock_rdlock(p_rwlock);
            code = sqlite3_errcode(ctx);
            msg = (char*)sqlite3_errmsg(ctx);
            pthread_rwlock_unlock(p_rwlock);
            #endif
        }
        else {
            code = 0;
            msg = (char*)"\0";
        }
    }
    bool isInit() override {
        return _isInit;
    }
    bool isOpen() override {
        return _isOpen;
    }
    int executeCmd(char* cmd) override {
        sqlite3_stmt* compiledStatement;
        const char* pzTail;
        int ret = -1;
        #ifdef USE_EXCLUSIVE_LOCK
        status = sqlite3_prepare(ctx, cmd, strlen(cmd), &compiledStatement, &pzTail);
        #else
        pthread_rwlock_wrlock(p_rwlock);
        status = sqlite3_prepare(ctx, cmd, strlen(cmd), &compiledStatement, &pzTail);
        pthread_rwlock_unlock(p_rwlock);
        #endif
        if(status != SQLITE_OK){
            ret = -1;
        }
        else {
            #ifdef USE_EXCLUSIVE_LOCK
            status = sqlite3_step(compiledStatement);
            #else
            pthread_rwlock_wrlock(p_rwlock);
            status = sqlite3_step(compiledStatement);
            pthread_rwlock_unlock(p_rwlock);
            #endif
            for(int loop = (int)true, times = 0; loop && times < 10;){
                switch(status){
                    case SQLITE_BUSY:
                        sleep(1);
                        #ifdef USE_EXCLUSIVE_LOCK
                        status = sqlite3_step(compiledStatement);
                        #else
                        pthread_rwlock_wrlock(p_rwlock);
                        status = sqlite3_step(compiledStatement);
                        pthread_rwlock_unlock(p_rwlock);
                        #endif
                        ++times;
                        if(status != SQLITE_DONE) sleep(1);
                        break;
                    case SQLITE_DONE: //  Возвращает флаг при операциях без результата (UPDATE|INSERT|DELETE)
                        loop = false;
                        ret = 0;
                        break;
                    case SQLITE_ROW: //  Возвращает флаг при операциях c возвратом результата (SELECT), если после применения fetchRow A.K.A.(sqlite3_step) нет данных то вернет SQLITE_DONE
                        loop = false;
                        ret = 0;
                        break;
                    case SQLITE_ERROR:
                        loop = false;
                        break;
                    case SQLITE_MISUSE:
                        loop = false;
                        break;
                }
            }
        }
        sqlite3_finalize(compiledStatement);
        return ret;
    }
    int executeCmd(char* cmd, DBC::TableIndex index) override {
        #ifdef USE_EXCLUSIVE_LOCK
        if(compiledStatement[index] != nullptr) sqlite3_finalize(compiledStatement[index]);
        status = sqlite3_prepare(ctx, cmd, strlen(cmd), &compiledStatement[index], &pzTail[index]);
        #else
        pthread_rwlock_rdlock(p_rwlock);
        if(compiledStatement[index] != nullptr) sqlite3_finalize(compiledStatement[index]);
        status = sqlite3_prepare(ctx, cmd, strlen(cmd), &compiledStatement[index], &pzTail[index]);
        pthread_rwlock_unlock(p_rwlock);
        #endif

        if(status != SQLITE_OK){
            sqlite3_finalize(compiledStatement[index]);
            compiledStatement[index] = nullptr;
        }
        return status;
    }
    int ResultIsNullOrEmpty(DBC::TableIndex index) override {
        if(compiledStatement[index] == NULL) return 0;
        return 1;
    }
    int fetchRow(DBC::TableIndex index) override {
        #ifdef USE_EXCLUSIVE_LOCK
        status = sqlite3_step(compiledStatement[index]);
        #else
        pthread_rwlock_wrlock(p_rwlock);
        status = sqlite3_step(compiledStatement[index]);
        pthread_rwlock_unlock(p_rwlock);
        #endif
        int ret = 0;
        for(int loop = (int)true, times = 0; loop && times < 10;++times){
            switch(status){
                case SQLITE_BUSY:
                    sleep(1);
                    #ifdef USE_EXCLUSIVE_LOCK
                    status = sqlite3_step(compiledStatement[index]);
                    #else
                    pthread_rwlock_wrlock(p_rwlock);
                    status = sqlite3_step(compiledStatement[index]);
                    pthread_rwlock_unlock(p_rwlock);
                    #endif
                    break;
                case SQLITE_DONE:
                    loop = false;
                    break;
                case SQLITE_ROW:
                    loop = false;
                    ret = 1;
                    break;
                case SQLITE_ERROR:
                    loop = false;
                    break;
                case SQLITE_MISUSE:
                    loop = false;
                    break;
            }
        }
        return ret;
    }
    int rowCount(DBC::TableIndex index) override {
        if(compiledStatement[index] != NULL) return 1;
        else return -1;
    }
    int rowIsNullOrEmpty(DBC::TableIndex index) override {
        return (compiledStatement[index] == NULL);
    }
    unsigned long lastInsertedID(DBC::TableIndex index, char* tableName) override {
        //sqlite3_last_insert_rowid(ctx); ->  из какой таблицы?
        char buf[256];
        sprintf(buf, "SELECT id from %s order by id desc limit 1;", tableName);
        sqlite3_stmt* tmp;
        const char* pzTail;

        long ret = -1;
        #ifdef USE_EXCLUSIVE_LOCK
        status = sqlite3_prepare(ctx, buf, strlen(buf), &tmp, &pzTail);
        #else
        pthread_rwlock_wrlock(p_rwlock);
        status = sqlite3_prepare(ctx, buf, strlen(buf), &tmp, &pzTail);
        pthread_rwlock_unlock(p_rwlock);
        #endif
        if(status != SQLITE_OK){
            sqlite3_finalize(tmp);
        }
        else {
            #ifdef USE_EXCLUSIVE_LOCK
            status = sqlite3_step(tmp);
            #else
            pthread_rwlock_wrlock(p_rwlock);
            status = sqlite3_step(tmp);
            pthread_rwlock_unlock(p_rwlock);
            #endif
            for(int loop = (int)true, times = 0; loop && times < 10;){
                switch(status){
                    case SQLITE_BUSY:
                        sleep(1);
                        #ifdef USE_EXCLUSIVE_LOCK
                        status = sqlite3_step(tmp);
                        #else
                        pthread_rwlock_wrlock(p_rwlock);
                        status = sqlite3_step(tmp);
                        pthread_rwlock_unlock(p_rwlock);
                        #endif
                        ++times;
                        break;
                    case SQLITE_ROW:
                    case SQLITE_DONE:
                        loop = false;
                        ret = 0;
                        break;
                    case SQLITE_ERROR:
                        loop = false;
                        break;
                    case SQLITE_MISUSE:
                        loop = false;
                        break;

                }
            }
            if(ret == 0){
                ret = (long)sqlite3_column_int(tmp, 0);
            }
        }
        sqlite3_finalize(tmp);
        return ret;
    }
    int freeResult(DBC::TableIndex index) override {
        status = sqlite3_finalize(compiledStatement[index]);
        if(status == SQLITE_OK){
            compiledStatement[index] = nullptr;
            return status;
        }
        else return -1;
    }
#ifdef USE_EXCLUSIVE_LOCK
    void exclusiveLock() override {
        pthread_rwlock_wrlock(this->p_rwlock);
    }
    void exclusiveUnlock() override {
        int leaks;
        for(auto i = 0UL; i < sizeof(this->compiledStatement) / sizeof(this->compiledStatement[0]); ++i) {
            if(this->compiledStatement[i] != nullptr) {
                leaks = *((int*)this->compiledStatement[i]);
                sqlite3_finalize(this->compiledStatement[i]);
                this->compiledStatement[i] = nullptr;
                printf("[%d -> %d]", leaks, *((int*)&this->compiledStatement[i]));
            }
            else printf("[%d]", *((int*)&this->compiledStatement[i]));
            leaks = 0;
        }
        printf("\n");
        pthread_rwlock_unlock(this->p_rwlock);
    }
#endif
};
#endif //ADB_SQLITEDBC_H
