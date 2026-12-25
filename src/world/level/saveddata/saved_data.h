#ifndef MCPSP_WORLD_LEVEL_SAVEDDATA_SAVED_DATA_H
#define MCPSP_WORLD_LEVEL_SAVEDDATA_SAVED_DATA_H

#include <string>

class CompoundTag;

class SavedData {
public:
    const std::string id;

    explicit SavedData(const std::string& id) : id(id), dirty(false) {}
    virtual ~SavedData() {}

    virtual void load(CompoundTag* tag) = 0;
    virtual void save(CompoundTag* tag) = 0;

    void setDirty() { setDirty(true); }
    void setDirty(bool d) { dirty = d; }
    bool isDirty() const { return dirty; }

private:
    bool dirty;
};

#endif
