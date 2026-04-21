#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <SDL2/SDL_mixer.h>
#include <SDL2/SDL_image.h>
#include <string>
#include <cstring>
#include <sstream>
#include <iostream>
#include <queue>

const int WINDOW_W = 800;
const int WINDOW_H = 600;
const int GRID_SIZE = 6;
const int CELL_SIZE = 60;
const int GRID_X = 130;
const int GRID_Y = 65;

enum Component { NONE = 0, BAT, FIO, RES, LED, BTN, BUZ };

struct PhaseData {
    std::string titulo;
    std::string intro[6];
    int introCount;
    int estoqueInicial[7];
    std::string sucessoTitulo;
    std::string sucessoTexto;
};

PhaseData fases[4] = {
    {"Fase 1 - Proteção Básica", {"Olá Berta! Pronto para encarar a Fase 1?", "Lembra: resistor é OBRIGATÓRIO!", "Se ligar LED direto na bateria...", "CUIDADO COM A FUMAÇA! 💨💨", "Bora montar, prodígio baiano!"}, 5, {0,1,4,1,1,0,0}, "PRODÍGIO", "Resolva de primeira! Tesla ficaria orgulhoso.\nExcelente! O circuito está funcionando perfeitamente!"},
    {"Fase 2 - Controle com Botão", {"Fase 2 liberada, gênio!", "Agora use o Push Button do kit!", "O botão tem que ficar no caminho...", "Senão o LED fica aceso o tempo todo!", "Não aperta muito forte não, hein? 😂"}, 5, {0,1,5,1,1,1,0}, "MESTRE DO CONTROLE!", "O botão liga e desliga perfeitamente!\nVocê é um verdadeiro engenheiro de Salvador!"},
    {"Fase 3 - Som com Buzzer", {"Fase 3: hora do barulho!", "Coloque o Módulo Buzzer Passivo!", "Resistor continua obrigatório...", "Senão o buzzer vai gritar mais alto que eu quando o circuito queima! 🔊", "Bora fazer barulho baiano!"}, 5, {0,1,4,1,1,1,1}, "BARULHO PERFEITO!", "LED aceso + buzzer tocando!\nVocê merece um acarajé de comemoração!"},
    {"Fase 4 - Circuito Completo", {"ÚLTIMA FASE, campeão!", "Use TUDO que aprendeu!", "Bateria + resistor + LED + botão + buzzer", "Se funcionar... você ESCAPOU!", "Tesla e eu estamos orgulhosos de você!"}, 5, {0,1,6,2,2,1,1}, "VOCÊ É O REI DOS CIRCUITOS!", "Circuito perfeito!"}
};

Component grid[GRID_SIZE][GRID_SIZE];
int rotacao[GRID_SIZE][GRID_SIZE];
int estoque[7];
int cursorX = 0, cursorY = 0;
Component pecaAtual = BAT;
int faseAtual = 0;
bool unlocked[4] = {true, false, false, false};

enum GameState { MENU, PHASE_SELECT, DIALOGO, PUZZLE, SUCESSO, FINAL };
GameState estado = MENU;
int dialogoIndex = 0;
int selectedPhase = 0;

TTF_Font* fontTitle = nullptr;
TTF_Font* fontNormal = nullptr;
TTF_Font* fontSmall = nullptr;

// Efeitos sonoros (WAV)
Mix_Chunk* sndError     = nullptr;
Mix_Chunk* sndExplosion = nullptr;
Mix_Chunk* sndSuccess   = nullptr;
Mix_Chunk* sndBgm       = nullptr;

// Musicas de fundo (MP3)
Mix_Music* musMenu   = nullptr;
Mix_Music* musGame   = nullptr;
Mix_Music* musPuzzle = nullptr;
Mix_Music* musAtual  = nullptr;

SDL_Texture* profLeoTex  = nullptr;
SDL_Texture* menuBgTex   = nullptr;

SDL_Window* window = nullptr;
SDL_Renderer* renderer = nullptr;

Uint32 lastInput = 0;
const Uint32 INPUT_DELAY = 160;

// ====================== AUDIO ======================
void tocarMusica(Mix_Music* musica) {
    if (musica == musAtual) return;
    Mix_HaltMusic();
    musAtual = musica;
    if (musica) Mix_PlayMusic(musica, -1);
}

void tocarEfeito(Mix_Chunk* chunk) {
    if (chunk) Mix_PlayChannel(-1, chunk, 0);
}

// ====================== FUNÇÃO DE TEXTO COM QUEBRA DE LINHA ======================
void drawText(const std::string& text, int x, int y, SDL_Color color, TTF_Font* font) {
    SDL_Surface* surf = TTF_RenderUTF8_Solid(font, text.c_str(), color);
    if (!surf) return;
    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, surf);
    SDL_Rect dst = {x, y, surf->w, surf->h};
    SDL_RenderCopy(renderer, tex, nullptr, &dst);
    SDL_FreeSurface(surf);
    SDL_DestroyTexture(tex);
}

void drawWrappedText(const std::string& text, int x, int y, int maxWidth, SDL_Color color, TTF_Font* font) {
    std::istringstream iss(text);
    std::string word, line;
    int currentY = y;
    while (iss >> word) {
        std::string testLine = line.empty() ? word : line + " " + word;
        int w;
        TTF_SizeUTF8(font, testLine.c_str(), &w, nullptr);
        if (w > maxWidth && !line.empty()) {
            drawText(line, x, currentY, color, font);
            currentY += TTF_FontLineSkip(font) + 2;
            line = word;
        } else {
            line = testLine;
        }
    }
    if (!line.empty()) drawText(line, x, currentY, color, font);
}

// ====================== VALIDAÇÃO ======================
bool allComponentsConnected() {
    int batX = -1, batY = -1;
    for (int y = 0; y < GRID_SIZE; y++) for (int x = 0; x < GRID_SIZE; x++) if (grid[y][x] == BAT) { batX = x; batY = y; goto found; }
found:
    if (batX == -1) return false;
    bool visited[GRID_SIZE][GRID_SIZE] = {};
    std::queue<std::pair<int,int>> q;
    q.push({batX, batY}); visited[batY][batX] = true;
    int dx[4] = {0,1,0,-1}, dy[4] = {-1,0,1,0};
    while (!q.empty()) {
        auto [cx, cy] = q.front(); q.pop();
        for (int d = 0; d < 4; d++) {
            int nx = cx + dx[d], ny = cy + dy[d];
            if (nx>=0 && nx<GRID_SIZE && ny>=0 && ny<GRID_SIZE && !visited[ny][nx] && grid[ny][nx] != NONE) {
                visited[ny][nx] = true;
                q.push({nx, ny});
            }
        }
    }
    for (int y = 0; y < GRID_SIZE; y++)
        for (int x = 0; x < GRID_SIZE; x++)
            if (grid[y][x] != NONE && !visited[y][x]) return false;
    return true;
}

bool validarCircuito() {
    int countBAT=0, countRES=0, countLED=0, countBTN=0, countBUZ=0;
    for (int y=0; y<GRID_SIZE; y++) for (int x=0; x<GRID_SIZE; x++) {
        if (grid[y][x]==BAT) countBAT++;
        if (grid[y][x]==RES) countRES++;
        if (grid[y][x]==LED) countLED++;
        if (grid[y][x]==BTN) countBTN++;
        if (grid[y][x]==BUZ) countBUZ++;
    }
    if (countBAT!=1 || countRES<1 || countLED<1) return false;
    if (faseAtual>=1 && countBTN<1) return false;
    if (faseAtual>=2 && countBUZ<1) return false;
    return allComponentsConnected();
}

void tocarBuzz() { tocarEfeito(sndSuccess); }

void reiniciarFase() {
    memset(grid, 0, sizeof(grid));
    memset(rotacao, 0, sizeof(rotacao));
    memcpy(estoque, fases[faseAtual].estoqueInicial, sizeof(estoque));
    cursorX = cursorY = 0;
    pecaAtual = BAT;
    dialogoIndex = 0;
}

void desenharComponente(int x, int y, Component c, int r) {
    SDL_Rect rect = {GRID_X + x*CELL_SIZE + 4, GRID_Y + y*CELL_SIZE + 4, CELL_SIZE-8, CELL_SIZE-8};
    switch (c) {
        case BAT:   SDL_SetRenderDrawColor(renderer,0,80,255,255); SDL_RenderFillRect(renderer,&rect); drawText("BAT",rect.x+12,rect.y+18,{255,255,255,255},fontSmall); break;
        case FIO:   SDL_SetRenderDrawColor(renderer,0,140,0,255); SDL_RenderFillRect(renderer,&rect);
                    SDL_SetRenderDrawColor(renderer,0,255,80,255);
                    if (r%2==0) SDL_RenderDrawLine(renderer,rect.x+8,rect.y+rect.h/2,rect.x+rect.w-8,rect.y+rect.h/2);
                    else        SDL_RenderDrawLine(renderer,rect.x+rect.w/2,rect.y+8,rect.x+rect.w/2,rect.y+rect.h-8); break;
        case RES:   SDL_SetRenderDrawColor(renderer,255,140,0,255); SDL_RenderFillRect(renderer,&rect);
                    drawText("RES",rect.x+8,rect.y+18,{255,255,255,255},fontSmall);
                    {SDL_Rect f1={rect.x+12,rect.y+22,10,8}; SDL_SetRenderDrawColor(renderer,255,0,0,255); SDL_RenderFillRect(renderer,&f1);}
                    {SDL_Rect f2={rect.x+26,rect.y+22,10,8}; SDL_SetRenderDrawColor(renderer,139,69,19,255); SDL_RenderFillRect(renderer,&f2);} break;
        case LED:   SDL_SetRenderDrawColor(renderer,220,20,20,255); SDL_RenderFillRect(renderer,&rect); drawText("LED",rect.x+12,rect.y+18,{255,255,0,255},fontSmall); break;
        case BTN:   SDL_SetRenderDrawColor(renderer,140,0,180,255); SDL_RenderFillRect(renderer,&rect);
                    drawText("BTN",rect.x+12,rect.y+18,{255,255,255,255},fontSmall);
                    {SDL_Rect btn={rect.x+18,rect.y+18,24,24}; SDL_SetRenderDrawColor(renderer,255,255,255,255); SDL_RenderDrawRect(renderer,&btn);} break;
        case BUZ:   SDL_SetRenderDrawColor(renderer,200,0,200,255); SDL_RenderFillRect(renderer,&rect); drawText("BUZ",rect.x+8,rect.y+18,{255,255,255,255},fontSmall); break;
        default: break;
    }
}

void desenharGrid() {
    SDL_SetRenderDrawColor(renderer,0,40,80,255);
    SDL_Rect bg = {GRID_X-10, GRID_Y-10, GRID_SIZE*CELL_SIZE+20, GRID_SIZE*CELL_SIZE+20};
    SDL_RenderFillRect(renderer,&bg);
    SDL_SetRenderDrawColor(renderer,0,255,255,255);
    for (int i=0; i<=GRID_SIZE; i++) {
        SDL_RenderDrawLine(renderer,GRID_X, GRID_Y+i*CELL_SIZE, GRID_X+GRID_SIZE*CELL_SIZE, GRID_Y+i*CELL_SIZE);
        SDL_RenderDrawLine(renderer,GRID_X+i*CELL_SIZE, GRID_Y, GRID_X+i*CELL_SIZE, GRID_Y+GRID_SIZE*CELL_SIZE);
    }
    for (int y=0; y<GRID_SIZE; y++)
        for (int x=0; x<GRID_SIZE; x++)
            if (grid[y][x] != NONE) desenharComponente(x,y,grid[y][x],rotacao[y][x]);
    SDL_SetRenderDrawColor(renderer,255,255,0,255);
    SDL_Rect cursorRect = {GRID_X + cursorX*CELL_SIZE + 2, GRID_Y + cursorY*CELL_SIZE + 2, CELL_SIZE-4, CELL_SIZE-4};
    SDL_RenderDrawRect(renderer,&cursorRect);
}

void desenharTelaPuzzle() {
    SDL_SetRenderDrawColor(renderer,10,20,40,255); SDL_RenderClear(renderer);
    drawText("MONTAGEM DE CIRCUITO", 90, 22, {0,255,255,255}, fontNormal);
    desenharGrid();

    SDL_SetRenderDrawColor(renderer,0,30,60,255);
    SDL_Rect pecasBg = {30,460,740,95}; SDL_RenderFillRect(renderer,&pecasBg);
    drawText("PECAS:", 45, 468, {0,255,255,255}, fontSmall);

    struct PecaInfo { Component c; const char* nome; };
    PecaInfo listaPecas[6] = {{BAT,"BAT"},{FIO,"FIO"},{RES,"RES"},{LED,"LED"},{BTN,"BTN"},{BUZ,"BUZ"}};
    int numPecas = (faseAtual == 0) ? 4 : (faseAtual == 1) ? 5 : 6;
    int px = 155;
    int pSpacing = (numPecas <= 4) ? 150 : (numPecas == 5) ? 120 : 100;
    for (int i = 0; i < numPecas; i++) {
        PecaInfo& pi = listaPecas[i];
        SDL_Color cor = (pecaAtual == pi.c) ? SDL_Color{255,255,0,255} : SDL_Color{0,255,255,255};
        drawText(std::string(pi.nome)+" x"+std::to_string(estoque[pi.c]), px, 468, cor, fontSmall);
        px += pSpacing;
    }

    drawText("[SETAS] Mover   [ESPACO] Colocar/Remover   [R] Rotacionar", 40, 518, {200,200,200,255}, fontSmall);
    drawText("[TAB] Trocar   [V] Validar   [ESC] Sair", 40, 548, {200,200,200,255}, fontSmall);
}

void desenharDialogoProfLeo() {
    SDL_SetRenderDrawColor(renderer,10,15,35,255); SDL_RenderClear(renderer);

    SDL_SetRenderDrawColor(renderer,0,255,255,255);
    SDL_Rect outer = {28,370,744,210}; SDL_RenderDrawRect(renderer,&outer);

    SDL_SetRenderDrawColor(renderer,10,15,35,255);
    SDL_Rect inner = {32,374,736,202}; SDL_RenderFillRect(renderer,&inner);

    if (profLeoTex) {
        SDL_Rect sprite = {44, 390, 108, 132};
        SDL_RenderCopy(renderer, profLeoTex, nullptr, &sprite);
    }

    drawText("Prof. Leo", 175, 382, {0,255,255,255}, fontNormal);
    drawWrappedText(fases[faseAtual].intro[dialogoIndex], 175, 422, 565, {0,255,255,255}, fontNormal);

    drawText("[ESPACO] Proximo", 488, 545, {180,180,180,255}, fontSmall);
}

void desenharMenu() {
    SDL_SetRenderDrawColor(renderer,5,5,20,255); SDL_RenderClear(renderer);
    if (menuBgTex) {
        SDL_Rect bgDst = {0, 0, WINDOW_W, WINDOW_H};
        SDL_RenderCopy(renderer, menuBgTex, nullptr, &bgDst);
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer,0,0,0,120);
    SDL_Rect overlay = {0,0,WINDOW_W,WINDOW_H}; SDL_RenderFillRect(renderer,&overlay);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);

    drawText("CIRCUIT ESCAPE", 140, 120, {0,255,255,255}, fontTitle);
    SDL_Color cor = (selectedPhase == 0) ? SDL_Color{255,255,0,255} : SDL_Color{200,200,200,255};
    drawText("> INICIAR JOGO", 260, 300, cor, fontNormal);
    drawText("SAIR", 330, 345, (selectedPhase==1)?SDL_Color{255,255,0,255}:SDL_Color{200,200,200,255}, fontNormal);
}

void desenharSelecaoFase() {
    SDL_SetRenderDrawColor(renderer, 5, 5, 25, 255); 
    SDL_RenderClear(renderer);
    drawText("SELECIONE A FASE", 210, 50, {255, 255, 255, 255}, fontTitle);

    int cardW = 150;
    int cardH = 220;
    int spacing = 25;
    int totalWidth = (4 * cardW) + (3 * spacing);
    int startX = (WINDOW_W - totalWidth) / 2;

    for (int i = 0; i < 4; i++) {
        int x = startX + i * (cardW + spacing);
        SDL_Rect card = {x, 150, cardW, cardH};

        if (i == selectedPhase) {
            SDL_SetRenderDrawColor(renderer, 0, 255, 255, 255); 
            SDL_Rect borda = {x - 4, 146, cardW + 8, cardH + 8};
            SDL_RenderDrawRect(renderer, &borda);
        }

        SDL_SetRenderDrawColor(renderer, unlocked[i] ? 0 : 30, unlocked[i] ? 40 : 30, unlocked[i] ? 80 : 30, 255);
        SDL_RenderFillRect(renderer, &card);

        std::string txt = "FASE " + std::to_string(i + 1);
        if (unlocked[i]) {
            drawText(txt, x + 25, 280, {0, 255, 255, 255}, fontNormal);
        } else {
            drawText(txt, x + 25, 280, {100, 100, 100, 255}, fontNormal);
            drawText("BLOQUEADA", x + 15, 320, {255, 0, 0, 255}, fontSmall);
        }
    }
}

void desenharErroSemResistor() {
    desenharTelaPuzzle();
    SDL_SetRenderDrawColor(renderer,180,0,0,255);
    SDL_Rect erroBox = {80,190,640,150}; SDL_RenderFillRect(renderer,&erroBox);
    SDL_SetRenderDrawColor(renderer,255,255,255,255); SDL_RenderDrawRect(renderer,&erroBox);
    drawText("SEM RESISTOR!", 175, 220, {255,255,0,255}, fontTitle);
    drawText("LED QUEIMOU!", 195, 268, {255,255,0,255}, fontTitle);
    SDL_RenderPresent(renderer);
    tocarEfeito(sndExplosion);
    tocarEfeito(sndError);
    SDL_Delay(3000);
}

void mostrarTelaFinal() {
    SDL_SetRenderDrawColor(renderer, 10, 10, 40, 255);
    SDL_RenderClear(renderer);
    drawText("PARABENS! VOCE ESCAPOU!", 80, 30, {255, 220, 0, 255}, fontNormal);
    drawText("Voce merece um 10!", 270, 85, {0, 255, 255, 255}, fontNormal);

    SDL_SetRenderDrawColor(renderer, 0, 30, 60, 255);
    SDL_Rect box = {50, 160, 700, 340};
    SDL_RenderFillRect(renderer, &box);

    const char* lista[] = {
        "1. 10graça", "2. 10mantelado", "3. 10controlado", "4. 10miolado",
        "5. 10carado", "6. 10graçado", "7. 10caralhado", "8. 10compensado",
        "9. 10orientado", "10. 10esperado", "11. 10ajustado", "12. 10regulado",
        "13. 10graçento", "14. 10virado"
    };

    for (int i = 0; i < 14; i++) {
        int col = i / 7;
        int row = i % 7;
        drawText(lista[i], 80 + (col * 300), 185 + (row * 35), {0, 255, 255, 255}, fontSmall);
    }

    drawText("Pressione ESPAÇO para reiniciar a jornada, mestre!", 120, 520, {255, 255, 255, 255}, fontSmall);
}

int main(int argc, char* argv[]) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) < 0 || TTF_Init() < 0 ||
        Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048) < 0 ||
        IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG) < 0) {
        std::cerr << "Erro SDL: " << SDL_GetError() << std::endl; return 1;
    }

    window = SDL_CreateWindow("Circuit Escape", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, WINDOW_W, WINDOW_H, SDL_WINDOW_SHOWN);
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);

    fontTitle = TTF_OpenFont("assets/PressStart2P-Regular.ttf", 32);
    fontNormal = TTF_OpenFont("assets/PressStart2P-Regular.ttf", 16);
    fontSmall  = TTF_OpenFont("assets/PressStart2P-Regular.ttf", 13);

    if (!fontTitle || !fontNormal || !fontSmall) {
        std::cerr << "ERRO: Coloque PressStart2P-Regular.ttf na mesma pasta!\n"; return 1;
    }

    profLeoTex = IMG_LoadTexture(renderer, "assets/prof_leo.png");
    menuBgTex  = IMG_LoadTexture(renderer, "assets/menu_background.png");

    sndError     = Mix_LoadWAV("assets/error.wav");
    sndExplosion = Mix_LoadWAV("assets/explosion.wav");
    sndSuccess   = Mix_LoadWAV("assets/success.wav");
    sndBgm       = Mix_LoadWAV("assets/bgm.wav");

    musMenu   = Mix_LoadMUS("assets/menu_music.mp3");
    musGame   = Mix_LoadMUS("assets/game_music.mp3");
    musPuzzle = Mix_LoadMUS("assets/puzzle_music.mp3");

    Mix_VolumeMusic(90);
    Mix_Volume(-1, 110);

    reiniciarFase();
    tocarMusica(musMenu);

    bool running = true;
    SDL_Event event;

    while (running) {
        while (SDL_PollEvent(&event)) if (event.type == SDL_QUIT) running = false;

        Uint32 now = SDL_GetTicks();
        if (now - lastInput < INPUT_DELAY) { SDL_Delay(10); continue; }

        const Uint8* keys = SDL_GetKeyboardState(nullptr);

        if (estado == MENU) { desenharMenu();
            tocarMusica(musMenu);
            if (keys[SDL_SCANCODE_DOWN]) { selectedPhase = 1; lastInput = now; }
            if (keys[SDL_SCANCODE_UP])   { selectedPhase = 0; lastInput = now; }
            if (keys[SDL_SCANCODE_SPACE] || keys[SDL_SCANCODE_E]) {
                if (selectedPhase == 0) { estado = PHASE_SELECT; tocarMusica(musGame); }
                else running = false;
                lastInput = now;
            }
        }
        else if (estado == PHASE_SELECT) { desenharSelecaoFase();
            tocarMusica(musGame);
            if (keys[SDL_SCANCODE_LEFT])  { selectedPhase = std::max(0, selectedPhase-1); lastInput = now; }
            if (keys[SDL_SCANCODE_RIGHT]) { selectedPhase = std::min(3, selectedPhase+1); lastInput = now; }
            if (keys[SDL_SCANCODE_SPACE] || keys[SDL_SCANCODE_E]) {
                if (unlocked[selectedPhase]) {
                    faseAtual = selectedPhase;
                    reiniciarFase();
                    estado = DIALOGO;
                    lastInput = now;
                }
            }
        }
        else if (estado == DIALOGO) {
            tocarMusica(musGame);
            desenharDialogoProfLeo();
            if (keys[SDL_SCANCODE_SPACE] || keys[SDL_SCANCODE_E]) {
                dialogoIndex++; lastInput = now;
                if (dialogoIndex >= fases[faseAtual].introCount) {
                    estado = PUZZLE;
                    tocarMusica(musPuzzle);
                }
            }
        }
        else if (estado == PUZZLE) { desenharTelaPuzzle();
            if (keys[SDL_SCANCODE_UP])    { cursorY = std::max(0, cursorY-1); lastInput=now; }
            if (keys[SDL_SCANCODE_DOWN])  { cursorY = std::min(GRID_SIZE-1, cursorY+1); lastInput=now; }
            if (keys[SDL_SCANCODE_LEFT])  { cursorX = std::max(0, cursorX-1); lastInput=now; }
            if (keys[SDL_SCANCODE_RIGHT]) { cursorX = std::min(GRID_SIZE-1, cursorX+1); lastInput=now; }

            if (keys[SDL_SCANCODE_TAB]) {
                do { pecaAtual = static_cast<Component>((static_cast<int>(pecaAtual)+1)%7); }
                while (estoque[pecaAtual]==0 && pecaAtual != NONE);
                lastInput = now;
            }

            if (keys[SDL_SCANCODE_SPACE] || keys[SDL_SCANCODE_E]) {
                if (grid[cursorY][cursorX] == NONE) {
                    if (estoque[pecaAtual] > 0) { grid[cursorY][cursorX] = pecaAtual; rotacao[cursorY][cursorX] = 0; estoque[pecaAtual]--; }
                } else {
                    Component removida = grid[cursorY][cursorX];
                    estoque[removida]++;
                    grid[cursorY][cursorX] = NONE;
                    rotacao[cursorY][cursorX] = 0;
                }
                lastInput = now;
            }

            if (keys[SDL_SCANCODE_R] && grid[cursorY][cursorX] != NONE) {
                rotacao[cursorY][cursorX] = (rotacao[cursorY][cursorX] + 1) % 4;
                lastInput = now;
            }

            if (keys[SDL_SCANCODE_V]) {
                lastInput = now;
                if (validarCircuito()) {
                    estado = SUCESSO;
                    tocarMusica(nullptr);
                    tocarBuzz();
                } else {
                    desenharErroSemResistor();
                }
            }

            if (keys[SDL_SCANCODE_ESCAPE]) { reiniciarFase(); estado = PHASE_SELECT; tocarMusica(musGame); lastInput=now; }
        }
        else if (estado == SUCESSO) {
            SDL_SetRenderDrawColor(renderer,0,0,0,255); SDL_RenderClear(renderer);
            drawText(fases[faseAtual].sucessoTitulo,100,80,{255,255,0,255},fontNormal);
            drawWrappedText(fases[faseAtual].sucessoTexto,60,200,680,{0,255,200,255},fontNormal);
            drawText("[ESPACO] Proxima fase",240,480,{255,255,255,255},fontSmall);

            if (keys[SDL_SCANCODE_SPACE] || keys[SDL_SCANCODE_E]) {
                lastInput = now;
                unlocked[faseAtual] = true;
                if (faseAtual < 3) unlocked[faseAtual+1] = true;
                faseAtual++;
                if (faseAtual >= 4) { estado = FINAL; tocarMusica(musMenu); }
                else { reiniciarFase(); estado = PHASE_SELECT; tocarMusica(musGame); }
            }
        }
        else if (estado == FINAL) {
            tocarMusica(musMenu);
            mostrarTelaFinal();
            if (keys[SDL_SCANCODE_SPACE] || keys[SDL_SCANCODE_ESCAPE]) {
                lastInput = now; faseAtual = 0; estado = MENU; tocarMusica(musMenu);
            }
        }

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    if (profLeoTex) SDL_DestroyTexture(profLeoTex);
    if (menuBgTex)  SDL_DestroyTexture(menuBgTex);
    TTF_CloseFont(fontTitle); TTF_CloseFont(fontNormal); TTF_CloseFont(fontSmall);
    if (sndError)     Mix_FreeChunk(sndError);
    if (sndExplosion) Mix_FreeChunk(sndExplosion);
    if (sndSuccess)   Mix_FreeChunk(sndSuccess);
    if (sndBgm)       Mix_FreeChunk(sndBgm);
    Mix_HaltMusic();
    if (musMenu)   Mix_FreeMusic(musMenu);
    if (musGame)   Mix_FreeMusic(musGame);
    if (musPuzzle) Mix_FreeMusic(musPuzzle);
    Mix_CloseAudio(); IMG_Quit(); TTF_Quit();
    SDL_DestroyRenderer(renderer); SDL_DestroyWindow(window); SDL_Quit();
    return 0;
}