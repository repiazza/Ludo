# Ludo para Android, Windows e Linux

Jogo offline para uma pessoa contra três adversários automáticos. O azul começa. A Heurística 2.0 mantém peso de risco 0,75 e horizonte de três dados. O mesmo motor em C controla as três plataformas.

## Instalar e jogar

No GitHub, abra **Actions → Ludo**, escolha a execução da PR e baixe o artefato **android-<commit>**. Extraia o ZIP. No Linux, confira a integridade com `sha256sum -c SHA256SUMS`. Abra o APK no telefone, autorizando a instalação pela origem usada se necessário, ou execute `adb install -r app-debug.apk`.

O pacote debug com.repiazza.ludo requer Android 6.0 ou superior, ARM64 ou x86_64 e OpenGL ES 2. A chave debug pode mudar entre builds. Se a assinatura for incompatível, **exporte os relatórios antes de desinstalar**. A desinstalação apaga o histórico interno. Não há chave privada no projeto.

Escolha **Jogar**. Com o telefone na horizontal, toque no dado e depois em uma peça legal ou no botão B1 a B4 correspondente. O prazo de 30 segundos inclui as duas ações. Ao expirar, a IA joga pelo azul. Toque em **Nova partida** após a vitória. Voltar encerra a partida atual. No desktop use Espaço, clique e Enter.

Em **Relatórios**, escolha a partida e o destino do ZIP no seletor do Android. O ZIP contém o histórico LAN 1.0 e as avaliações AI 1.0. Compartilhe pelo gerenciador de arquivos. Nada é enviado automaticamente. As partidas interrompidas com fechamento normal têm resultado ABORTED. Depois de morte do processo, um par sem fechamento válido aparece como incompleto. Uma partida em memória não é restaurada após a morte do processo.

## Compilar sem Android Studio

Use Git, JDK 17, Android SDK Command-line Tools e ANDROID_HOME. Inclua sdkmanager no PATH e confirme as licenças aplicáveis com `sdkmanager --licenses`. No Linux, execute `scripts/build-android.sh` na raiz. O script instala os pacotes via SDK Manager e verifica o APK com apksigner, zipalign, aapt e readelf. Em Windows, instale os mesmos pacotes e execute `gradlew.bat :app:assembleDebug` na pasta android.

- Gradle Wrapper 8.9 com SHA-256, Android Gradle Plugin 8.7.3, SDK e Build Tools 35/35.0.0
- minSdk 23, targetSdk 34 para manter o enquadramento da janela nativa sem edge-to-edge obrigatório nesta versão de teste
- NDK r28c 28.2.13676358, CMake 3.22.1, arm64-v8a e x86_64
- [Raylib 5.5](https://github.com/raysan5/raylib/tree/c1ab645ca298a2801097931d1079b10ff7eb9df8) em revisão fixa via FetchContent. Consulte LICENSE-raylib.txt.
- Saída em `android/app/build/outputs/apk/debug/app-debug.apk`

Para recompilar com o SDK pronto, rode `cd android && ./gradlew --no-daemon :app:assembleDebug`. Para usar um checkout local exato da Raylib, acrescente `-PraylibDir=/caminho/absoluto/raylib`.

No Linux instale GCC, G++, CMake 3.22+, Git, xorg-dev e libgl1-mesa-dev. No Windows use MSYS2 MinGW64 com GCC, Git, CMake e Ninja. Execute na raiz:

```sh
cmake -S . -B build
cmake --build build
./build/laboratorio --selftest
./build/ludo
```

## Motor e validação

A revisão inicial de src/main.c é o main_lan.c de 56.742 bytes com SHA-256 `80176c66f0ea2c28401d8c7629165e2d1589b0304869204d5204712fd24a03fc`. O laboratório histórico inclui esse motor pelo caminho de compilação. O arquivo main.c antigo do ZIP não participa da build.

O CMake adapta uma cópia do backend Android da Raylib no diretório de build. O glue JNI da NativeActivity fornece a entrada, a fila de eventos e internalDataPath. A thread nativa trata toque primário, pausa, projeção e relatórios privados. Não há JNI por quadro. A câmera usa 980 × 750 e a transformação inversa ignora as margens. Na perda de foco são descartados os toques e dois deltas, pois EndDrawing mede o tempo antes de processar eventos. As regras e os pesos permanecem no fonte compartilhado.

Execute `scripts/core.sh` em Linux com GCC ou CC=clang. O teste compara o SHA-256 das trajetórias de 1.024 partidas com a referência anterior ao porte. Cada linha registra partida, turno, jogador, dado, escolha, próximo jogador, estado, sequência de seis e 16 posições. O laboratório alterna assentos e primeiro jogador. O teste não compara scores intermediários em ponto flutuante.

Em um diretório vazio, execute o binário report_test e passe o arquivo LAN concluído a tests/replay_check.py com Python 3. O teste avança o relógio em passos de um segundo, reproduz a partida automática e verifica também reinício e interrupção. O verificador é específico para partidas totalmente automáticas com timeout do azul. Consulte .github/workflows/build.yml para os cinco jobs e scripts/smoke.sh para o procedimento ADB.

## Homologação manual pendente

- [ ] Instalar em ARM64, abrir offline, conferir HUD, recortes e margens em duas proporções.
- [ ] Testar toque duplo, grupos, captura, bônus, vitória e nova partida.
- [ ] Usar Home e bloqueio por mais de 30 s durante espera, animação e seleção. Conferir tempo e ausência de lançamento duplicado.
- [ ] Exportar o ZIP, abrir ambos os arquivos no destino e conferir o resultado.
- [ ] Forçar parada, verificar histórico incompleto e novo identificador.
- [ ] Medir memória e latência em partidas consecutivas e executar em aparelho com páginas de 16 KiB.

O CI também gera o pacote isolado com.repiazza.ludo.simulation com `assembleSimulation`. Somente essa variante avança o tempo em 31 segundos por quadro ativo para produzir uma partida automática no emulador. O artefato simulator-only destina-se a testes. Para jogar use app-debug.apk.
