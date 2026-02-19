//
// Created by user on 26.02.2025.
//

#ifndef ADB_DBC_H
#define ADB_DBC_H
#define USE_EXCLUSIVE_LOCK
//Database connector
class DBC {

public:
    enum TableIndex {
        TRAIN = 0,
        VAN,
        SNAP,
        RFID,
        TMP
    };

    //Контракт
    //open() возвращает "0" если соединение успешно или другое число в случае ошибки
    //isInit() возвращает ИСТИНА если инициализация контекста выполнена
    //executeCmd() возвращает "0" при удачноm выполнении команды
    //ResultIsNullOrEmpty возвращает "0" если нет данных в другом случае положительное число - количество наборов данных
    //fetchRow() возвращает НЕ "0" если все ок (sqlite(return 1) | MySQL(return row!=NULL))
    //rowIsNullOrEmpty() возвращает "true" если нет данных
    virtual int open() = 0;
    virtual int close() = 0;
    virtual void getError(int& code, char*& msg) = 0;
    virtual bool isInit() = 0;
    virtual bool isOpen() = 0;
    virtual int executeCmd(char* cmd) = 0;
    virtual int executeCmd(char* cmd, DBC::TableIndex index) = 0;
    virtual int ResultIsNullOrEmpty(DBC::TableIndex index) = 0;
    virtual int fetchRow(DBC::TableIndex index) = 0;
    virtual int rowCount(DBC::TableIndex index) = 0;
    virtual int rowIsNullOrEmpty(DBC::TableIndex index) =0;
    virtual unsigned long lastInsertedID(DBC::TableIndex index, char* tableName) = 0;
    virtual int freeResult(DBC::TableIndex index) = 0;

    virtual void getResultChar(char* dst, const DBC::TableIndex& index, const int& column, size_t maxLen) = 0;
    virtual bool getResultBool(const DBC::TableIndex& index, const int& column) = 0;
    virtual short getResultShort(const DBC::TableIndex& index, const int& column) = 0;
    virtual unsigned short getResultUShort(const DBC::TableIndex& index, const int& column) = 0;
    virtual int getResultInt(const DBC::TableIndex& index, const int& column) = 0;
    virtual unsigned int getResultUInt(const DBC::TableIndex& index, const int& column) = 0;
    virtual float getResultFloat(const DBC::TableIndex& index, const int& column) = 0;
    virtual double getResultDouble(const DBC::TableIndex& index, const int& column) = 0;
    virtual long getResultLong(const DBC::TableIndex& index, const int& column) = 0;
    virtual std::string getResultString(const DBC::TableIndex& index, const int& column) = 0;

#ifdef USE_EXCLUSIVE_LOCK
    virtual void exclusiveLock() = 0;
    virtual void exclusiveUnlock() = 0;
#endif
    virtual ~DBC() = default;
    char* PROVIDER;
private:

};
#endif //ADB_DBC_H
