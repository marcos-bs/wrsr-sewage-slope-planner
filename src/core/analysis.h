#pragma once
// Segue o esgoto de cada origem até o destino e lista o que impede a passagem.
// Avalia só inclinação e ligação: não verifica capacidade do cano nem energia das bombas.
#include "network.h"
#include "profile.h"

#include <vector>

namespace esgoto {

enum class Verdict { Pass, Fail, Unknown };
enum class ProblemKind { BadSlope, DeadEnd, Loop, Unverifiable };

struct Step {
    int pipe;
    bool reversed;             // percorrido de b para a
    Profile profile;           // no sentido do fluxo
};

// Trecho de um prédio ao seguinte, com uma ou mais emendas soltas no meio. É a unidade que o jogo avalia.
struct Section {
    int firstStep, lastStep;
    float startHeight, endHeight;
    bool ok;
    int badPipe;               // cano que mais sobe, se !ok; senão -1
};

struct Path {
    int startNode;
    std::vector<Step> steps;
    std::vector<Section> sections;
    Verdict verdict;
    bool reachesEnd = false;   // chegou a um emissário ou estação, mesmo com trecho ruim no meio
    bool tested = true;        // falso: trecho solto, só para mostrar; nenhum esgoto chega a ele
};

struct Problem {
    ProblemKind kind;
    int pipe;                  // -1 se não se aplica
    int node;                  // -1 se não se aplica
    Vec3 where;
    float rise = 0;            // BadSlope: quanto o trecho sobe, em metros
};

struct Report {
    Verdict verdict = Verdict::Unknown;
    std::vector<int> pipes;          // canos da rede avaliada, em ordem
    std::vector<Path> paths;
    std::vector<Problem> problems;   // cada um aparece uma vez
    bool hasPlanned = false;         // há cano ou prédio em projeto na rede
};

// Pontos do cano no sentido do fluxo; usa as pontas se não houver pontos gravados.
std::vector<Vec3> flowPoints(const Network& net, int pipe, bool reversed);

Report analyze(const Network& net, int anyPipe, const SlopeRule& rule);

// Falso se o cano não está em nenhum caminho avaliado: o resultado da rede não vale para ele.
bool wasTested(const Report& report, int pipe);

// Para um cano fora dos caminhos avaliados: acrescenta o trecho dele, de um prédio ao seguinte, sem mudar
// o resultado da rede. Não faz nada se o sentido do trecho não for conhecido.
void addLooseSection(Report& report, const Network& net, int pipe, const SlopeRule& rule);

// Caminho a mostrar para o cano clicado: o primeiro com problema ou, sem problema, o mais longo.
int pathToShow(const Report& report, int clickedPipe);

}  // namespace esgoto
