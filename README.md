# Vale Voxel

Protótipo didático de exploração e construção em um mundo de blocos, com terreno procedural e um explorador original. O menu abre no navegador e o jogo abre em uma janela nativa do Windows.

## Executar no VS Code com MSYS2

Abra a pasta que contém `vox.c` no VS Code. Com o GCC do MSYS2 UCRT64 instalado, execute `.\build-gcc.cmd` no PowerShell. O script procura o compilador no caminho padrão `C:\msys64\ucrt64\bin` e no PATH, compila e abre o menu. Para uma instalação em outro diretório, passe o caminho da pasta bin como primeiro argumento.

## Executar no Visual Studio 2022

1. No Visual Studio Installer, instale **Desenvolvimento para desktop com C++** com o Windows SDK. O compilador dessa carga de trabalho também compila C.
2. Extraia o ZIP e abra `ValeVoxel.vcxproj` no Visual Studio.
3. Selecione **Release | x64** e pressione **Ctrl+F5**. O executável abre o menu em `http://127.0.0.1:8765/`. Clique em **Jogar**. Se a janela ficar atrás do navegador, use **Alt+Tab**.
4. A janela deve estar em foco. Clique nela para capturar o mouse se necessário.

Também dá para executar `build.bat` no **x64 Native Tools Command Prompt for VS 2022**. O script compila e inicia o programa. Mantenha a pasta `web` junto ao executável. O projeto do Visual Studio copia essa pasta automaticamente para a saída de compilação.

| Controle | Ação |
|---|---|
| WASD e mouse | Andar e olhar |
| Espaço + movimento | Pular e subir degraus de um bloco com espaço acima |
| V | Alternar câmera traseira, frontal e primeira pessoa |
| Segurar o clique esquerdo | Minerar bloco até ele quebrar. Solte para interromper |
| Clique direito | Colocar bloco |
| 1 / 2 / 3 | Selecionar grama, terra ou pedra |
| Esc | Voltar ao menu mantendo a sessão em memória |

Use a primeira pessoa para editar com precisão. O modo frontal serve para observar o personagem e pausa a edição de blocos. Pare de caminhar para ver o explorador mexer os braços, inspecionar a mão e olhar ao redor. Fechar a janela nativa encerra o servidor e descarta as alterações no mundo. **Multijogador** abre uma área informativa no menu. Esta versão é single-player.

## Computação gráfica no código

| Conceito | Onde aparece |
|---|---|
| Superfícies e sólidos | Faces de quadriláteros, blocos e volumes do avatar |
| Visibilidade | Teste de profundidade, descarte de faces traseiras e omissão das faces entre blocos adjacentes |
| Iluminação | Luz direcional quente, luz ambiente do céu e profundidade atmosférica |
| Sombreamento | `GL_FLAT` e `GL_SMOOTH`, com oclusão ambiente calculada nos cantos das faces do terreno |
| Círculos | Sol em `GL_TRIANGLE_FAN`, com 40 segmentos |
| Antialiasing | `GL_LINE_SMOOTH` na mira, com mistura alfa. O efeito depende do driver |
| Transformações | Câmera em perspectiva e animação hierárquica com matrizes da cabeça, pernas e braços |

O mundo tem 64 × 20 × 64 células de um byte, armazenadas em memória. A GPU recebe uma lista de desenho de faces expostas do terreno, refeita quando um bloco ou o modo de sombreamento muda. O loop tem teto de 60 quadros por segundo e fica ocioso com a janela oculta ou minimizada. O terreno usa shaders GLSL 1.20 quando o driver oferece OpenGL compatível com essa linguagem. Os shaders geram materiais pixelados por tipo de bloco e atenuam o detalhe subpixel à distância. As funções são carregadas pelo WGL. Se o shader não inicializar, o terreno usa o pipeline fixo, assim como o avatar e a interface. O console informa qual caminho foi ativado. Win32 e WGL cuidam da janela e do contexto, GDI apresenta o quadro e Winsock fornece o HTTP local. Não há dependências de terceiros.

## Integração entre menu e jogo

`web/index.html`, `web/style.css` e `web/menu.js` implementam o menu. `terrain_shader.h` contém os shaders e o carregamento das funções OpenGL. `vox.c` implementa o servidor HTTP local, a janela, a câmera e a renderização. `voxel.h` contém o mundo, as colisões e a seleção de blocos por raio.

| Requisição | Efeito |
|---|---|
| `GET /` | Carrega o menu |
| `POST /api/jogar` | Solicita abrir ou restaurar a janela nativa |
| `GET /api/opcoes` | Lê o estado solicitado das opções gráficas |
| `POST /api/opcoes/suave/0` ou `/1` | Alterna o sombreamento plano ou suave |
| `POST /api/opcoes/aa/0` ou `/1` | Desativa ou ativa a suavização da mira |

Os POSTs usam o cabeçalho `X-Vale-Voxel: 1`. O servidor escuta somente em `127.0.0.1:8765`. As chamadas enviam mensagens para a thread da janela, que é dona do contexto OpenGL.
