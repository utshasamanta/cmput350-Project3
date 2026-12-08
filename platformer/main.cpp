#include <iostream>
#include <string>

#include "GameScenes.h"

int main(int argc, char* argv[]) {
    std::string resourcePath = "assets/";
    if (argc >= 3 && argv[1] == std::string("-path")) {
        resourcePath = argv[2];
    }
    if (!resourcePath.empty() && resourcePath.back() != '/') {
        resourcePath += '/';
    }

    std::cout << "Usage: " << argv[0] << " [-path resource_path]\n";
    std::cout << "Using resource path: " << resourcePath << '\n';

    Game::Engine engine(1024, 768, "The Upside Down");
    auto startMenu = Game::CreateStartMenuScene(engine, resourcePath);
    startMenu->GetWindowManager().GetWindow()->requestFocus();
    engine.AddScene(std::move(startMenu));
    engine.Run();
    return 0;
}
