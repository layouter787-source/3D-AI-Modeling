# AMATCH 3D AI

Aplicação Android independente de modelação 3D para telemóvel e tablet. Esta branch é uma base órfã: não tem histórico pai, ficheiros herdados ou dependências de `main` ou de ferramentas de análise externas.

## Primeira versão

A app é construída do zero com Android View e Canvas, sem biblioteca de editor externa. Inclui uma viewport 2.5D leve com grelha e eixos, cubo, esfera, cilindro e cone, seleção por toque, câmara orbitável por arrasto, modos mover/rodar/escala, duplicação, apagar, undo, cores, AMATCH AI local, wireframe, sólido com wireframe, seleção de objeto/vértice/aresta/face e operações de malha como extrude, bevel, inset, subdivide, mirror, triangulate e smooth.

A renderização está isolada em `EditorView.java` e o domínio de objetos está em `SceneObject.java`, deixando espaço para substituir a viewport por OpenGL ES/WebGL nativo quando a base de edição estiver validada em dispositivos.

## AMATCH AI por API

O botão `AI` abre a configuração integrada. O utilizador introduz a sua API key, escolhe `gpt-4o-mini`, `gpt-4.1-mini`, `gpt-4.1` ou `o4-mini` e descreve a operação. A app faz uma chamada HTTPS assíncrona à API de chat, converte a resposta num comando de cena e mantém a operação local disponível quando não existe chave. A chave fica apenas nas preferências locais do Android e nunca é exportada para o JSON da cena.

## Build

Abrir a pasta no Android Studio com Android SDK 35. O projeto requer JDK 17 ou superior e Android Gradle Plugin 8.7.3. A geração do wrapper Gradle é feita pelo Android Studio ou por uma instalação local de Gradle.

## Branch

Nome técnico da branch: `amatch-3d-ai`. Nome da aplicação: `AMATCH 3D AI`.
