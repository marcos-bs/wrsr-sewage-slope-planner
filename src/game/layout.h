// Endereços e deslocamentos do jogo 1.2.0.9. Evidências em docs/pesquisa/memoria-do-jogo.md.
#pragma once
#include <cstddef>
#include <cstdint>

namespace esgoto::layout {

constexpr uint32_t kStamp = 0x6B05A574;   // carimbo do executável

// Objetos globais (a partir do início do executável)
constexpr size_t kGame = 0xA1EF20;        // objeto da partida
constexpr size_t kInput = 0xA9EC50;       // C3D_INPUT
constexpr size_t kWorld = 0x9DDC88;       // ponteiro; +kTerrain é C3D_TERRAIN*
constexpr size_t kTerrain = 0xF78;

// Objeto da partida
constexpr size_t kMouseGround = 0xF9C;    // posição do mouse no terreno (3 floats)
// Com qualquer um destes bytes ligado, o jogo ignora o clique no mapa (mouse sobre a interface)
constexpr size_t kMouseOverUi[] = {0xFEC, 0xFEE, 0xFF3};
constexpr size_t kBuildings = 0x11BB8;    // vetor de ponteiros (início, fim)
constexpr size_t kTool = 0xD4C8;          // item de menu em uso; nulo sem ferramenta
constexpr size_t kWindows = 0xCB60;       // vetor de janelas abertas, a da frente primeiro
constexpr size_t kWaterPipes = 0xFB90;    // ponteiro para a rede de água e esgoto

// Rede
constexpr size_t kNodes = 0x298, kPipes = 0x2B0;   // vetores de ponteiros

// Cano
constexpr size_t kPipePoints = 0x08, kPointStride = 24;   // traçado entre as pontas, sem elas; posição no início do item
constexpr size_t kPipeA = 0x20, kPipeB = 0x28, kPipeLength = 0x11C, kPipeSize = 0x124, kPipeKind = 0x12C, kPipeBuilt = 0x141;
constexpr int kWaterKind = 0x10, kSewageMin = 5, kSewageMax = 9;

// Ponto
constexpr size_t kNodePos = 0x04, kNodePipes = 0x28, kNodeBuildings = 0x70, kNodeConnections = 0x88;

// Prédio
constexpr size_t kBuildingModel = 0x318, kBuildingPos = 0x3A0, kBuildingDone = 0x604, kBuildingConnections = 0xA10;

// Modelo de prédio
constexpr size_t kModelConnections = 0x300, kModelType = 0x368;
constexpr int kTypeVehicleStation = 0, kTypePump = 0x5D, kTypeTank = 0x5E, kTypeDischarge = 0x5F, kTypeTreatment = 0x62;

// Conexão, no prédio e no modelo
constexpr size_t kConnStride = 0x60, kConnIn = 4, kConnOut = 5, kConnPos = 8, kConnPipe = 0x28, kConnNode = 0x30;
constexpr int kConnSewage = 0x14;

// Item de menu e janela
constexpr size_t kItemModel = 0x48;       // nome no início do item
constexpr size_t kWindowObject = 0x240;

// C3D_INPUT: um byte por tecla do DirectInput (Esc = 1)
constexpr size_t kEscDown = 0x001, kEscPress = 0x101, kMouseDown = 0x300, kMousePress = 0x301;

}  // namespace esgoto::layout
