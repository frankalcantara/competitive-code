// ============================================================================
// modelo_io.cpp — Leitura rápida de entradas de olimpíada em C++23
// ============================================================================
//
// Este arquivo é um MODELO, não a solução de P1, P2 ou P3. O main do fim lê
// todos os inteiros do arquivo e imprime apenas a quantidade e a soma, para
// você conferir que a leitura está correta. Troque esse bloco de teste pela
// lógica do problema; o leitor e o escritor ficam.
//
// Os três enunciados de exemplo têm o mesmo formato no nível dos bytes:
// inteiros separados por espaços, tabs ou quebras de linha, com sinal
// opcional. P1, P2 e P3 só mudam a QUANTIDADE e a ORDEM dos inteiros.
// Portanto, um único leitor de inteiros atende aos três:
//
//   P1:  N Q  A[0] ... A[N-1]  (val idx) x Q
//   P2:  N K  (A B) x K
//   P3:  N    nums[0] ... nums[N-1]
//
// Uso:
//   modelo_io < entrada.txt          (entrada padrão, como nos juízes)
//   modelo_io entrada.txt            (abre o arquivo pelo caminho)
//
// Compilação de referência (MSVC):
//   cl /std:c++latest /O2 /EHsc /W4 /permissive- /Zc:__cplusplus /utf-8 modelo_io.cpp
//
// Compilação com GCC/Clang:
//   g++     -std=c++23 -O2 -Wall -Wextra modelo_io.cpp -o modelo_io
//   clang++ -std=c++23 -O2 -Wall -Wextra modelo_io.cpp -o modelo_io
//
// -O2 é o que os juízes costumam usar; -O3 pode desenrolar mais o laço de
// dígitos, mas aumenta o código. Não conte com -march=native no servidor do
// juiz: o binário é compilado lá, com as flags dele.
//
// ============================================================================
// 1. O QUE ESTE MODELO FAZ, EM ORDEM DE IMPORTÂNCIA
// ============================================================================
//
// (a) LÊ BYTES, NÃO TOKENS.
//     std::cin >> x e scanf("%d", &x) precisam descobrir onde um token
//     começa e termina, interpretar o sinal, converter dígitos e atualizar
//     estado de stream. O laço deste arquivo faz só o necessário: pula
//     espaços, lê o sinal, acumula dígitos e para no primeiro byte que não
//     é dígito.
//
// (b) UM READ POR BLOCO, NÃO UM READ POR INTEIRO.
//     O programa faz uma chamada de sistema a cada 1 MiB, não a cada número.
//     O custo de uma syscall é da ordem de centenas de nanossegundos a
//     microssegundos; diluído em 1 MiB, é irrelevante.
//
// (c) BLOCO DE 1 MiB: O PARSER LÊ DADOS QUENTES.
//     O kernel acabou de escrever o bloco na memória do processo. O parser
//     consome esse bloco imediatamente, enquanto ele ainda está no cache L2
//     ou L3. Ler um arquivo de 100 MB de uma vez também funciona, mas gasta
//     100 MB de RAM, provoca page faults e expulsa o cache; o ganho costuma
//     ser nulo ou negativo.
//
// (d) SEM CHECAGEM DE LIMITE A CADA BYTE.
//     Antes de começar um inteiro, o leitor garante que há pelo menos 64
//     bytes disponíveis no buffer. Um inteiro de 64 bits tem no máximo 20
//     dígitos; 64 bytes cobrem sinal, dígitos e separadores com folga. Assim
//     o laço de dígitos não precisa testar "cheguei ao fim do buffer?" a
//     cada byte: ele só olha o sentinela colocado depois dos dados válidos.
//
// (e) SENTINELA 0x7F (DEL).
//     Depois dos dados válidos colocamos 64 bytes 0x7F. Esse valor não é
//     espaço (não é <= ' '), não é dígito e não é sinal. O laço de espaços
//     para nele; o laço de dígitos para nele. É a "muralha" que substitui a
//     comparação com o fim do buffer em cada iteração.
//
// (f) ARITMÉTICA UNSIGNED E COMPLEMENTO DE DOIS.
//     Acumulamos a magnitude em unsigned. Overflow de signed é
//     comportamento indefinido; o de unsigned é módulo 2^N. No fim,
//     U{0} - magnitude e a conversão para o tipo signed produzem o valor
//     correto em complemento de dois, inclusive INT_MIN e LLONG_MIN.
//
// (g) SEM ALOCAÇÃO POR TOKEN.
//     Não criamos std::string, std::string_view ou std::vector a cada
//     número. O leitor devolve o valor por referência e o buffer é
//     reaproveitado.
//
// (h) SAÍDA BUFFERIZADA.
//     A saída também é um bloco de 1 MiB. std::to_chars converte inteiros
//     sem locale e sem alocação; write() só é chamado quando o bloco enche
//     ou no fim. std::endl faria flush a cada linha e destruiria o ganho.
//
// ============================================================================
// 2. AS ALTERNATIVAS E POR QUE ELAS NÃO SÃO O PADRÃO AQUI
// ============================================================================
//
// A regra geral: em olimpíada, o gargalo de I/O costuma ser a camada de
// biblioteca e o número de syscalls, não a CPU do parser. Otimizações
// exóticas (SIMD, branchless, threads) só valem depois que o básico está
// resolvido e medido.
//
// std::cin com sync_with_stdio(false) e tie(nullptr)
//     É a otimização mínima e obrigatória se você usar iostreams. Mesmo
//     assim, cada operator>> passa por sentry, locale, facets, chamadas
//     virtuais e locking. Para milhões de inteiros, perde por um fator
//     grande para um parser próprio. Use cin apenas se a legibilidade for
//     mais importante que o tempo.
//
// scanf / printf
//     Interpretam a string de formato a cada chamada e usam locale. São
//     mais rápidos que cin padrão, mas ainda pagam uma camada de biblioteca
//     por token. Para entradas pequenas, são perfeitamente aceitáveis.
//
// std::from_chars
//     É locale-independent, correto e padrão. Custa uma chamada de
//     biblioteca e exige o par (primeiro, último), mas não aceita um
//     sentinela e não sabe pular espaços sozinho. Para código didático ou
//     entradas moderadas, é uma excelente escolha. Para dezenas de milhões
//     de inteiros, o laço manual costuma vencer; meça na sua plataforma.
//
// fread
//     É uma camada sobre read(). Em pedidos grandes, muitas implementações
//     chamam read() diretamente para o destino, mas ainda há lock e estado
//     do FILE*. Aqui usamos read()/_read() no descritor cru. A contrapartida
//     é que não se pode misturar esse leitor com cin/scanf no mesmo fluxo.
//
// mmap / MapViewOfFile
//     Mapeia o arquivo no espaço de endereços e evita a cópia kernel->usuário.
//     Para leitura sequencial, read() em blocos costuma empatar ou vencer,
//     porque o kernel já mantém o arquivo no page cache e a cópia é barata.
//     mmap brilha em acesso aleatório e em arquivos enormes; tem a
//     desvantagem de exigir caminho de arquivo (não funciona com stdin pipe)
//     e de não ter um sentinela natural no fim. Se for usar, veja
//     cap03/04-mmap.cpp e cap03/14-map-room.cpp. No Windows, CreateFileMapping
//     + MapViewOfFile; no POSIX, mmap + madvise(MADV_SEQUENTIAL).
//
// Ler o arquivo inteiro de uma vez
//     Pode ser mais rápido quando o arquivo cabe folgado na memória e você
//     usa std::make_unique_for_overwrite<char[]> (ou std::string::
//     resize_and_overwrite, C++23) para não zerar o buffer. Mesmo assim,
//     para arquivos de olimpíada, o bloco de 1 MiB é mais seguro e costuma
//     ser tão rápido quanto. Se quiser a versão de arquivo inteiro, leia o
//     tamanho com fstat/_fstat64, aloque tamanho + 64, leia em laço e
//     preencha a margem com o sentinela.
//
// SIMD (estilo simdjson)
//     Consegue achar separadores e validar máscaras de dígitos em paralelo,
//     mas o ganho aparece em formatos complexos (JSON) e em números longos.
//     Para inteiros curtos, o custo de máscaras, shifts e tabelas de shuffle
//     costuma comer o ganho; o gargalo vira a largura de banda de memória.
//     Um parser escalar bem escrito já fica próximo do limite de memória.
//
// Branchless
//     Laços de dígitos branchless existem, mas a dependência serial da
//     magnitude (v = 10*v + d) e as máscaras extras costumam deixá-los mais
//     lentos que o branch previsível de "é dígito?". O preditor de desvio
//     acerta quase sempre em entradas regulares.
//
// Várias threads
//     Você poderia dividir o arquivo em faixas e parsear em paralelo, mas
//     precisaria achar fronteiras de token, sincronizar a soma/estrutura e
//     pagar o custo de threads. Para 10^6--10^7 inteiros, uma thread já dá
//     conta; para entradas gigantes, o gargalo costuma ser disco/rede, não
//     a CPU do parser. Não complique antes de medir.
//
// O_DIRECT / io_uring / readahead explícito
//     O_DIRECT exige alinhamento e pula o page cache, o que normalmente
//     piora a leitura sequencial de um arquivo pequeno/médio. io_uring é
//     excelente para muitas requisições concorrentes, não para um único
//     fluxo sequencial. posix_fadvise(POSIX_FADV_SEQUENTIAL) e
//     readahead() podem ajudar em Linux, mas read() sequencial já dispara
//     o readahead do kernel; meça antes de adicionar.
//
// ============================================================================
// 3. O QUE NÃO FAZER
// ============================================================================
//
// - std::endl dentro de laço: '\n' + flush; um write por linha.
// - std::cin >> com sync ligado: sincroniza com stdio a cada leitura.
// - std::getline + std::stoi por linha: aloca uma string por linha.
// - std::string ou std::vector criado por token: alocação no caminho quente.
// - push_back sem reserve quando o tamanho é conhecido.
// - Misturar read() com cin/scanf no mesmo descritor: os buffers ficam
//   fora de sincronia e bytes são perdidos.
// - while (!cin.eof()): eof() só fica verdadeiro depois de uma leitura
//   falhar; o padrão correto é while (cin >> x) ou while (leitor.ler(x)).
// - Confiar em isdigit() de <cctype>: depende de locale e pode ser uma
//   chamada de função; a comparação (unsigned)(c - '0') <= 9 é local.
// - __builtin_prefetch manual: o acesso é sequencial, o read() já trouxe o
//   bloco e o prefetcher de hardware cobre o resto; o prefetch explícito
//   costuma só adicionar instruções.
//
// Este leitor cobre inteiros, que é o formato dos três exemplos. Para ler
// palavras ou linhas, std::getline é aceitável (uma alocação por linha) ou
// adapte a mesma ideia com uma margem do tamanho máximo do token. Não
// misture getline/cin com read() no mesmo fluxo: os buffers ficam fora de
// sincronia.
//
// ============================================================================
// 4. COMO MEDIR (sem se enganar)
// ============================================================================
//
// Redirecione um arquivo, nunca digite no terminal:
//   ./modelo_io < entrada.txt
//
// Rode pelo menos 5 vezes; descarte a primeira (cache frio) e use a mediana.
// Compare nanossegundos por inteiro, não o tempo total de arquivos de
// tamanhos diferentes. Se quiser investigar a camada de sistema:
//   perf stat -e cycles,instructions,cache-misses ./modelo_io < entrada.txt
//
// O tempo depende de: tamanho dos números (mais dígitos = mais iterações),
// proporção de negativos, cache do disco, page cache do sistema, CPU e
// compilador. Não existe um número universal; meça a sua entrada.
//
// ============================================================================

#define _CRT_SECURE_NO_WARNINGS  // MSVC marca _open/_read como "inseguras" (C4996)

#include <algorithm>      // std::min
#include <cerrno>         // errno, EINTR
#include <charconv>       // std::to_chars
#include <concepts>       // std::integral, std::signed_integral
#include <cstddef>        // std::size_t, std::ptrdiff_t
#include <cstdio>         // std::fprintf, stdin, stdout
#include <cstring>        // std::memmove, std::memcpy, std::memset
#include <limits>         // std::numeric_limits
#include <memory>         // std::make_unique_for_overwrite
#include <string_view>    // std::string_view
#include <type_traits>    // std::make_unsigned_t

#ifdef _WIN32
#  include <fcntl.h>      // _O_RDONLY, _O_BINARY
#  include <io.h>         // _read, _write, _open, _close, _setmode, _fileno
#else
#  include <fcntl.h>      // open, O_RDONLY
#  include <unistd.h>     // read, write, close
#endif

// O namespace isola os nomes do resto do programa. Em um arquivo de
// olimpíada, você pode removê-lo e usar Leitor/Escritor globalmente; aqui
// ele deixa claro o que é infraestrutura de I/O e o que é solução.
namespace io {

// ============================================================================
// 5. CONSTANTES DE AFINAÇÃO
// ============================================================================
//
// BLOCO: quantos bytes pedimos ao kernel por vez. 1 MiB é um bom equilíbrio:
//   - pequeno o bastante para caber no L2/L3 de um núcleo moderno;
//   - grande o bastante para que uma syscall a cada 1 MiB seja irrelevante.
//   Se você medir, experimente 64 KiB, 256 KiB, 1 MiB e 4 MiB. O melhor
//   varia com a CPU; 1 MiB raramente é uma escolha ruim.
//
// MARGEM: quantos bytes de folga garantimos antes de iniciar um token.
//   Um inteiro de 64 bits tem no máximo 20 dígitos, mais sinal, mais
//   separadores. 64 bytes é uma margem confortável e ocupa exatamente uma
//   linha de cache típica. Se você for ler strings longas com este mesmo
//   esquema, aumente a margem para o maior token possível + 1.
//
// SENTINELA: 0x7F (DEL). Não é espaço (<= ' '), não é dígito, não é sinal.
//   Escolhemos um valor > ' ' para que o laço de espaços pare nele. Se
//   usássemos '\0', o laço de espaços o pularia e precisaríamos de outra
//   condição de parada.
//
inline constexpr std::size_t BLOCO = std::size_t{1} << 20;  // 1 MiB
inline constexpr std::size_t MARGEM = 64;         // bytes de guarda
inline constexpr std::size_t ESPACO_INTEIRO = 32; // pior caso de 64 bits + folga
inline constexpr unsigned char SENTINELA = 0x7F;  // DEL

// O maior inteiro de 64 bits tem 20 dígitos; com sinal e separador, 32 bytes
// bastam. A margem precisa ser pelo menos isso para o parser nunca passar da
// muralha no meio de um token. O bloco precisa ser bem maior que a margem.
static_assert(MARGEM >= ESPACO_INTEIRO, "MARGEM pequena demais para um inteiro de 64 bits");
static_assert(BLOCO > MARGEM, "BLOCO precisa ser maior que a margem");

// ============================================================================
// 6. CAMADA DE SISTEMA: read/write crus
// ============================================================================
//
// Estas funções isolam a diferença entre POSIX e Windows. Elas retornam 0
// em EOF ou erro; o leitor trata os dois como fim da entrada. Em um programa
// de olimpíada, não há muito o que fazer com um erro de leitura além de
// parar; se você quiser diagnosticar, guarde errno e imprima em stderr.
//
namespace detalhe {

inline std::size_t lerBytes(int fd, char* destino, std::size_t capacidade) noexcept {
#ifdef _WIN32
    // _read usa "unsigned int" no tamanho; 1 MiB cabe com folga. O min()
    // deixa a função correta mesmo se alguém aumentar BLOCO no futuro.
    const unsigned int pedido = static_cast<unsigned int>(
        std::min(capacidade,
                 static_cast<std::size_t>(std::numeric_limits<unsigned int>::max())));
    for (;;) {
        const int lidos = ::_read(fd, destino, pedido);
        if (lidos > 0) return static_cast<std::size_t>(lidos);
        if (lidos == 0) return 0;                     // EOF
        if (errno != EINTR) return 0;                 // erro real
        // EINTR: a chamada foi interrompida por um sinal; tente de novo.
    }
#else
    for (;;) {
        const ssize_t lidos = ::read(fd, destino, capacidade);
        if (lidos > 0) return static_cast<std::size_t>(lidos);
        if (lidos == 0) return 0;                     // EOF
        if (errno != EINTR) return 0;                 // erro real
    }
#endif
}

inline std::size_t escreverBytes(int fd, const char* origem, std::size_t tamanho) noexcept {
#ifdef _WIN32
    const unsigned int pedido = static_cast<unsigned int>(
        std::min(tamanho,
                 static_cast<std::size_t>(std::numeric_limits<unsigned int>::max())));
    for (;;) {
        const int escritos = ::_write(fd, origem, pedido);
        if (escritos >= 0) return static_cast<std::size_t>(escritos);
        if (errno != EINTR) return 0;
    }
#else
    for (;;) {
        const ssize_t escritos = ::write(fd, origem, tamanho);
        if (escritos >= 0) return static_cast<std::size_t>(escritos);
        if (errno != EINTR) return 0;
    }
#endif
}

}  // namespace detalhe

// No Windows, stdin/stdout começam em modo texto: o runtime traduz CRLF e
// pode tratar Ctrl+Z como EOF. Para ler bytes exatamente como estão no
// arquivo e para não pagar a tradução de cada '\n' na saída, mudamos para
// modo binário. No POSIX não há diferença. Fica fora de detalhe porque é
// uma configuração que o main deve chamar explicitamente.
inline void modoBinario() noexcept {
#ifdef _WIN32
    ::_setmode(::_fileno(stdin), _O_BINARY);
    ::_setmode(::_fileno(stdout), _O_BINARY);
#endif
}

// ============================================================================
// 7. ARQUIVO DE ENTRADA COM RAII
// ============================================================================
//
// O leitor trabalha com um descritor (int), não com FILE* nem ifstream.
// Este wrapper abre o arquivo com O_BINARY/_O_BINARY e fecha no destrutor.
// Se nenhum caminho for passado, fd() devolve 0, que é stdin em POSIX e
// Windows.
//
class Arquivo {
public:
    Arquivo() = default;  // fd_ = 0: entrada padrão, não é nosso, não fechar

    ~Arquivo() { fechar(); }

    Arquivo(const Arquivo&) = delete;
    Arquivo& operator=(const Arquivo&) = delete;

    [[nodiscard]] bool abrir(const char* caminho) noexcept {
        fechar();
#ifdef _WIN32
        fd_ = ::_open(caminho, _O_RDONLY | _O_BINARY);
#else
        fd_ = ::open(caminho, O_RDONLY);
#endif
        dono_ = fd_ >= 0;
        return fd_ >= 0;
    }

    [[nodiscard]] int fd() const noexcept { return fd_; }

    void fechar() noexcept {
        if (dono_ && fd_ >= 0) {
#ifdef _WIN32
            ::_close(fd_);
#else
            ::close(fd_);
#endif
        }
        fd_ = -1;
        dono_ = false;
    }

private:
    int fd_ = 0;        // 0 = stdin
    bool dono_ = false; // só fechamos o que abrimos
};

// ============================================================================
// 8. LEITOR DE INTEIROS
// ============================================================================
//
// O buffer tem BLOCO + MARGEM bytes:
//   [ dados válidos ................ ][ MARGEM bytes 0x7F ]
//   ^buffer_                         ^fim_                 ^buffer_ + BLOCO + MARGEM
//
// pos_ aponta para o próximo byte ainda não consumido; fim_ aponta para o
// primeiro byte depois dos dados válidos. A margem começa em fim_ e existe
// justamente para o parser poder "passar do fim" com segurança.
//
class Leitor {
public:
    explicit Leitor(int fd)
        : fd_(fd),
          buffer_(std::make_unique_for_overwrite<char[]>(BLOCO + MARGEM)) {
        // make_unique_for_overwrite não zera o buffer: evitamos um memset
        // de 1 MiB que seria imediatamente sobrescrito pelo read().
        pos_ = buffer_.get();
        fim_ = buffer_.get();
    }

    Leitor(const Leitor&) = delete;
    Leitor& operator=(const Leitor&) = delete;

    // Lê um inteiro com sinal. Para entradas válidas, devolve false somente
    // se não há mais nenhum inteiro (fim de arquivo ou apenas espaços
    // restantes). Entrada malformada não é o alvo deste modelo.
    //
    // T pode ser int, long long, short etc. Use o menor tipo que couber no
    // problema: acumular em 32 bits é mais barato que em 64 bits, mas a
    // diferença só aparece em volumes enormes. Para somas, use long long
    // independentemente do tipo lido.
    template <std::signed_integral T>
    [[nodiscard]] bool ler(T& valor) {
        garantir();

        char* p = pos_;
        unsigned char c = static_cast<unsigned char>(*p);

        // Pula whitespace ASCII. '\r' (13), '\n' (10), '\t' (9) e ' ' (32)
        // são todos <= ' ' (32). O sentinela 0x7F é > ' ', então este laço
        // para exatamente na muralha. Como todo juiz moderno, assumimos
        // ASCII (ou compatível); em EBCDIC os códigos de dígitos não são
        // contíguos e esta aritmética não valeria.
        while (c <= ' ') {
            ++p;
            c = static_cast<unsigned char>(*p);
        }

        // Chegamos ao sentinela: não há mais dados. Não avançamos pos_
        // para além da muralha; assim uma chamada seguinte também vê o fim.
        if (c == SENTINELA) {
            pos_ = p;
            return false;
        }

        // Sinal. Aceitamos '+' além de '-', porque alguns geradores de
        // entrada escrevem +1. O sinal é resolvido uma única vez; o laço
        // de dígitos não tem branch de sinal.
        bool negativo = false;
        if (c == '-' || c == '+') {
            negativo = (c == '-');
            ++p;
            c = static_cast<unsigned char>(*p);
        }

        // Magnitude em unsigned. O teste (unsigned)(c - '0') <= 9 é uma
        // única comparação: para '0'..'9' o resultado é 0..9; para
        // qualquer outro byte, o wrap-around produz um valor > 9.
        //
        // O compilador transforma magnitude * 10 em shift + lea; não há
        // divisão nem módulo no caminho quente.
        using U = std::make_unsigned_t<T>;
        U magnitude = 0;
        for (;;) {
            const unsigned digito = static_cast<unsigned>(c) - static_cast<unsigned>('0');
            if (digito > 9) break;
            magnitude = static_cast<U>(magnitude * static_cast<U>(10) + static_cast<U>(digito));
            ++p;
            c = static_cast<unsigned char>(*p);
        }

        pos_ = p;

        // Para negativos, U{0} - magnitude dá o padrão de bits correto em
        // complemento de dois, inclusive para INT_MIN/LLONG_MIN, sem
        // overflow de signed. A conversão de unsigned para signed é
        // bem-definida módulo 2^N desde C++20.
        //
        // Não validamos se o valor cabe em T. O enunciado promete a faixa
        // (por exemplo, |A[i]| <= 10^4); checar limites a cada número seria
        // trabalho extra no caminho quente. Se a entrada puder ser
        // maliciosa, compare magnitude com std::numeric_limits<T>::max()
        // antes da conversão.
        valor = negativo ? static_cast<T>(static_cast<U>(0) - magnitude)
                         : static_cast<T>(magnitude);
        return true;
    }

private:
    // Garante que há MARGEM bytes acessíveis a partir de pos_. O caminho
    // quente é um único compare: fim_ - pos_ >= 64. O reabastecimento só
    // acontece uma vez a cada ~1 MiB.
    void garantir() {
        if (static_cast<std::size_t>(fim_ - pos_) < MARGEM) {
            reabastecer();
        }
    }

    void reabastecer() {
        // Preserva os poucos bytes que sobraram (no máximo MARGEM - 1).
        // Eles podem conter o começo do próximo token, que não pode ser
        // perdido na troca de bloco. O memmove é de <= 63 bytes, desprezível.
        // É memmove, não memcpy, porque origem e destino podem se sobrepor:
        // pos_ pode estar depois de buffer_, e as duas faixas se cruzam.
        const std::size_t restante = static_cast<std::size_t>(fim_ - pos_);
        if (restante != 0 && pos_ != buffer_.get()) {
            std::memmove(buffer_.get(), pos_, restante);
        }
        pos_ = buffer_.get();
        fim_ = buffer_.get() + restante;

        // Lê até ter pelo menos MARGEM bytes ou até o EOF. Em arquivo
        // regular, a primeira leitura enche quase todo o BLOCO. Em pipe,
        // read() pode devolver menos; o laço garante a margem mínima.
        while (static_cast<std::size_t>(fim_ - buffer_.get()) < MARGEM && !eof_) {
            const std::size_t ocupado = static_cast<std::size_t>(fim_ - buffer_.get());
            const std::size_t espaco = BLOCO - ocupado;
            if (espaco == 0) break;

            const std::size_t lidos = detalhe::lerBytes(fd_, fim_, espaco);
            if (lidos == 0) {
                eof_ = true;
                break;
            }
            fim_ += lidos;
        }

        // Arquivos criados no Bloco de Notas do Windows podem começar com
        // o BOM UTF-8 (EF BB BF). Ele não é whitespace; sem descartá-lo,
        // o parser o veria como um token inválido. Só precisa ser feito
        // uma vez, no começo absoluto do arquivo.
        if (primeiro_) {
            primeiro_ = false;
            const std::size_t total = static_cast<std::size_t>(fim_ - buffer_.get());
            if (total >= 3 &&
                static_cast<unsigned char>(buffer_[0]) == 0xEF &&
                static_cast<unsigned char>(buffer_[1]) == 0xBB &&
                static_cast<unsigned char>(buffer_[2]) == 0xBF) {
                pos_ = buffer_.get() + 3;
            }
        }

        // Muralha. Escrever MARGEM bytes em fim_ é seguro porque fim_ nunca
        // passa de buffer_ + BLOCO e o buffer tem BLOCO + MARGEM bytes.
        std::memset(fim_, SENTINELA, MARGEM);
    }

    int fd_;
    std::unique_ptr<char[]> buffer_;
    char* pos_;
    char* fim_;
    bool eof_ = false;
    bool primeiro_ = true;  // ainda não verificamos o BOM?
};

// ============================================================================
// 9. ESCRITOR DE INTEIROS E TEXTO
// ============================================================================
//
// A ideia é simétrica ao leitor: acumular em um bloco de 1 MiB e chamar
// write() poucas vezes. std::to_chars converte um inteiro para texto sem
// alocação, sem locale e sem stream. Não use std::endl no laço; ele faria
// um flush por linha. Em algumas bibliotecas, um writer manual de dígitos
// vence to_chars por pouco; to_chars fica aqui por correção e legibilidade.
// Se a saída for o gargalo, meça as duas versões.
//
class Escritor {
public:
    explicit Escritor(int fd)
        : fd_(fd),
          buffer_(std::make_unique_for_overwrite<char[]>(BLOCO)) {
        pos_ = buffer_.get();
        fim_ = buffer_.get() + BLOCO;
    }

    ~Escritor() { descarregar(); }

    Escritor(const Escritor&) = delete;
    Escritor& operator=(const Escritor&) = delete;

    void caractere(char c) {
        if (pos_ == fim_) descarregar();
        *pos_++ = c;
    }

    void texto(std::string_view s) {
        while (!s.empty()) {
            if (pos_ == fim_) descarregar();
            const std::size_t n = std::min(
                s.size(), static_cast<std::size_t>(fim_ - pos_));
            std::memcpy(pos_, s.data(), n);
            pos_ += n;
            s.remove_prefix(n);
        }
    }

    // Serve para qualquer inteiro (com ou sem sinal), exceto bool.
    //
    // std::to_chars escreve DIRETO no buffer de saída. Se houvesse um
    // array temporário + texto(), pagaríamos uma cópia de até 20 bytes por
    // número; em 10^7 números, isso é uma varredura extra de ~200 MB.
    // 32 bytes cobrem o pior caso de 64 bits (20 dígitos + sinal).
    template <std::integral T>
        requires (!std::same_as<T, bool>)
    void inteiro(T valor) {
        if (static_cast<std::size_t>(fim_ - pos_) < ESPACO_INTEIRO) {
            descarregar();
        }
        // 32 bytes garantem que to_chars não falha para inteiros de até
        // 64 bits; não precisamos checar resultado.ec.
        const auto resultado = std::to_chars(pos_, fim_, valor);
        pos_ = resultado.ptr;
    }

    void novaLinha() { caractere('\n'); }

    // Chamado pelo destrutor e disponível para quem quiser forçar o flush.
    void descarregar() {
        const char* p = buffer_.get();
        std::size_t restante = static_cast<std::size_t>(pos_ - buffer_.get());
        while (restante != 0) {
            const std::size_t escritos = detalhe::escreverBytes(fd_, p, restante);
            if (escritos == 0) break;  // erro de escrita: não há o que fazer aqui
            p += escritos;
            restante -= escritos;
        }
        pos_ = buffer_.get();
    }

private:
    int fd_;
    std::unique_ptr<char[]> buffer_;
    char* pos_;
    char* fim_;
};

}  // namespace io

// ============================================================================
// 10. MAIN DE TESTE — SUBSTITUA PELA SOLUÇÃO
// ============================================================================
//
// O main abaixo NÃO resolve P1, P2 nem P3. Ele apenas consome todos os
// inteiros do arquivo e imprime quantidade e soma. Rode com os exemplos
// dos enunciados para confirmar que o leitor está funcionando.
//
// Para adaptar, use os laços abaixo. Note que o leitor não sabe nada sobre
// N, Q ou K: ele só entrega o próximo inteiro. A estrutura do problema
// fica no main, o que é exatamente o que queremos. Os exemplos usam
// std::vector; inclua <vector> na sua solução. Se o enunciado tiver T casos
// de teste, leia T uma vez e coloque os laços dentro de um for de casos.
//
// ---------------------------------------------------------------------------
// P1 — O Caixa da Casa de Contagem
// ---------------------------------------------------------------------------
//   int n, q;
//   if (!entrada.ler(n) || !entrada.ler(q)) return 0;
//
//   std::vector<int> a(n);
//   for (int& x : a) entrada.ler(x);
//
//   // ... inicialize a soma dos pares ...
//
//   for (int i = 0; i < q; ++i) {
//       int val, idx;
//       entrada.ler(val);
//       entrada.ler(idx);
//       // ... atualize a conta idx e a soma dos pares ...
//       // ... escreva a resposta com saida.inteiro(...) e '\n' ...
//   }
//
// ---------------------------------------------------------------------------
// P2 — O Muro do Mosteiro
// ---------------------------------------------------------------------------
//   int n, k;
//   if (!entrada.ler(n) || !entrada.ler(k)) return 0;
//
//   for (int i = 0; i < k; ++i) {
//       int a, b;
//       entrada.ler(a);
//       entrada.ler(b);
//       // ... diferenca no array de eventos ...
//   }
//   // ... calcule as alturas e a mediana ...
//
// ---------------------------------------------------------------------------
// P3 — O Nível do Agrimensor
// ---------------------------------------------------------------------------
//   int n;
//   if (!entrada.ler(n)) return 0;
//
//   long long somaTotal = 0;  // use long long: a soma pode crescer
//   std::vector<int> nums(n);
//   for (int& x : nums) {
//       entrada.ler(x);
//       somaTotal += x;
//   }
//   // ... percorra com soma a esquerda ...
//
// ============================================================================
int main(int argc, char* argv[]) {
    // Não chamamos std::ios_base::sync_with_stdio(false) nem cin.tie(nullptr)
    // porque não usamos cin/cout. O leitor e o escritor falam diretamente
    // com os descritores 0 (stdin) e 1 (stdout). Misturar os dois mundos no
    // mesmo fluxo seria um erro; aqui não há mistura.
    io::modoBinario();

    io::Arquivo arquivo;
    if (argc > 1 && !arquivo.abrir(argv[1])) {
        std::fprintf(stderr, "erro: nao foi possivel abrir '%s'\n", argv[1]);
        return 1;
    }

    io::Leitor entrada(arquivo.fd());
    io::Escritor saida(1);  // 1 = stdout

    // ---- Teste do leitor: consome qualquer um dos três formatos ----
    // Todos os enunciados são sequências de inteiros; este laço prova que
    // o leitor atravessa N, Q, saldos, ajustes, arestas etc. sem conhecer
    // a estrutura. Troque-o pela leitura estruturada mostrada acima.
    long long quantidade = 0;
    long long soma = 0;
    long long valor = 0;
    while (entrada.ler(valor)) {
        ++quantidade;
        soma += valor;
    }

    saida.texto("inteiros lidos: ");
    saida.inteiro(quantidade);
    saida.texto("\nsoma: ");
    saida.inteiro(soma);
    saida.caractere('\n');

    // O destrutor de saida faz o flush final. Se você chamar std::exit()
    // em algum ponto, destructores não rodam; nesse caso chame
    // saida.descarregar() antes.
    return 0;
}
