#include "raft.h"
#include "resourceManager.h"
#include "rlgl.h"
#include "cmath"

void Raft::InitBoundingBox(){
    // Model raftModel = R.GetModel("raft");
    // BoundingBox localBounds = GetModelBoundingBox(raftModel);

    float halfWidth  = 300.0f;
    float halfLength = 220.0f;
    float deckY      = position.y+25.0f;
    float thickness  = 30.0f;

    boundingBox = {
        {
            position.x - halfWidth,
            deckY - thickness,
            position.z - halfLength
        },
        {
            position.x + halfWidth,
            deckY,
            position.z + halfLength
        }
    };
}


bool Raft::PlayerInRange(Vector3 playerPosition, float dist){
    float range = dist;
    float rangeSq = range * range;

    Vector3 d = Vector3Subtract(playerPosition, position);
    d.y = 0.0f;

    return Vector3LengthSqr(d) <= rangeSq;

}

void Raft::Update(const Player& player, float dt)
{
    (void)dt;
    // Optional future bobbing
    position.y = 80.0f + sinf(GetTime() * 0.5f) * 10.9f; //max Y of the water plane's up motion is 10.9f
    if (PlayerInRange(player.position, 500.0f)){
        showMessage = true; 
    }else{
        showMessage = false;
    }
}

void Raft::Draw()
{
    //positions of the peices 

    //rlDisableBackfaceCulling();
    DrawModelEx(R.GetModel("raft"), position, Vector3{0, 0, 0}, 0.0f, Vector3{scale, scale, scale}, WHITE); //draw the ghost raft. 

    if (hasBody)
        DrawModel(R.GetModel("raftBody"), position, scale, GRAY); //darken the boards.

    if (hasMast)
        DrawModel(R.GetModel("raftMast"), position, scale, WHITE);

    if (hasBoom)
        DrawModel(R.GetModel("raftBoom"), position, scale, WHITE);

    if (hasSail)
        DrawModel(R.GetModel("raftSail"), position, scale, WHITE);

    
}