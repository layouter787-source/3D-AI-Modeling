# AMATCH 3D AI

Aplicação Android independente de modelação 3D para telemóvel e tablet. Esta branch é uma base órfã: não tem histórico pai, ficheiros herdados ou dependências de `main` ou de ferramentas de análise externas.

## Primeira versão

A app é construída do zero com Android View e OpenGL ES. Inclui viewport 3D com perspectiva e profundidade, grelha, câmara orbital, pinch-to-zoom, cubo, esfera, cilindro e cone, seleção, mover/rodar/escala por toque, duplicação, apagar, undo, wireframe, sólido com wireframe e operações iniciais de malha como extrude, bevel e subdivide.

A renderização está isolada em `GLSceneView.java` e o domínio de objetos está em `SceneObject.java`. A camada `AiClient.java` normaliza os providers Gemini, GPT, Claude, NVIDIA NIM, Grok e Tripo.

## AMATCH AI por API

O botão `CHAT` abre um chat com provider, API key e modelo. Sem provider e API key o chat fica bloqueado: não existe modo local de IA. As respostas são JSON estruturado, validadas e só depois convertidas em operações da cena. Tripo é tratado como geração assíncrona de asset 3D, não como chat.

## Build

Abrir a pasta no Android Studio com Android SDK 35. O projeto requer JDK 17 ou superior e Android Gradle Plugin 8.7.3. A geração do wrapper Gradle é feita pelo Android Studio ou por uma instalação local de Gradle.

## Branch

Nome técnico da branch: `amatch-3d-ai`. Nome da aplicação: `AMATCH 3D AI`.
