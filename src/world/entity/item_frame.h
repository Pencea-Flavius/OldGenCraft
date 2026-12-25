
#ifndef MCPSP_WORLD_ENTITY_ITEM_FRAME_H
#define MCPSP_WORLD_ENTITY_ITEM_FRAME_H

#include "world/entity/hanging_entity.h"
#include "world/item/item_instance.h"

class ItemFrame : public HangingEntity {
    typedef HangingEntity super;
public:
    ItemFrame(Level* level);
    ItemFrame(Level* level, int xTile, int yTile, int zTile, int dir);

    virtual int  getWidth()  { return 9; }
    virtual int  getHeight() { return 9; }
    virtual void dropItem();
    virtual int  getEntityTypeId() const;
    virtual bool interact();
    virtual void tick();
    virtual void remove();
    virtual bool shouldRenderAtSqrDistance(float distance);

    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

    const ItemInstance& getItem() const { return item; }
    int  getRotation() const { return rotation; }
    void setItem(const ItemInstance& it);
    void setRotation(int r) { rotation = r % 4; }

private:

    ItemInstance item;
    int rotation;

    void dropMapDecoration();
};

#endif
