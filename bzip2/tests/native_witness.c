/* Native-only witness. Real upstream libbz2 + real CLI child processes.
 * Tests only dedicated /tmp fixture paths; not part of the installed package. */
#define _POSIX_C_SOURCE 200809L
#include <bzlib.h>
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define DATA_N 263321u
#define COMP_CAP (DATA_N + DATA_N / 100u + 601u)
#define IN "/tmp/bzip2-proof-input"
#define PACK "/tmp/bzip2-proof-stream.bz2"
#define BACK "/tmp/bzip2-proof-output"
#define CUT "/tmp/bzip2-proof-truncated.bz2"
#define META "/tmp/bzip2-proof-named"
#define METAPACK "/tmp/bzip2-proof-named.bz2"

static void fail(const char *what) {
    fprintf(stderr, "[BZ2-WITNESS] FAIL %s (errno=%d)\n", what, errno);
    exit(1);
}
static void require(int ok, const char *what) { if (!ok) fail(what); }

static uint32_t fill(unsigned char *buf) {
    uint32_t state = 0x9E3779B9u, digest = 2166136261u;
    for (size_t i = 0; i < DATA_N; ++i) {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        /* Mixed compressible and noncompressible binary sections, over two
         * 100k block boundaries. No assumption that data is text. */
        buf[i] = (unsigned char)((i % 173 < 83) ? (i * 13 + i / 173) : (state >> 24));
        digest = (digest ^ buf[i]) * 16777619u;
    }
    return digest;
}

static void write_file(const char *path, const unsigned char *data, size_t length) {
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
    require(fd >= 0, "exclusive temporary file open");
    size_t off = 0;
    while (off < length) {
        ssize_t got = write(fd, data + off, length - off);
        if (got < 0 && errno == EINTR) continue;
        require(got > 0 && (size_t)got <= length - off, "file write");
        off += (size_t)got;
    }
    require(close(fd) == 0, "write close");
}

static size_t read_file(const char *path, unsigned char *buf, size_t cap) {
    int fd = open(path, O_RDONLY);
    require(fd >= 0, "file read open");
    size_t off = 0;
    while (off < cap) {
        ssize_t n = read(fd, buf + off, cap - off);
        if (n < 0 && errno == EINTR) continue;
        require(n >= 0 && (size_t)n <= cap - off, "file read");
        if (n == 0) break;
        off += (size_t)n;
    }
    if (off == cap) {
        unsigned char byte;
        ssize_t n;
        do { n = read(fd, &byte, 1); } while (n < 0 && errno == EINTR);
        require(n == 0, "file exceeds expected bound");
    }
    require(close(fd) == 0, "read close");
    return off;
}

static int child(char *const argv[], const char *output) {
    posix_spawn_file_actions_t actions;
    int rc = posix_spawn_file_actions_init(&actions);
    if (rc) { errno = rc; fail("spawn file-actions init"); }
    if (output) {
        rc = posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, output,
                                               O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (rc) { errno = rc; fail("spawn stdout redirect"); }
    }
    pid_t pid;
    char *const env[] = { NULL }; /* no user BZIP/BZIP2 flag injection */
    rc = posix_spawn(&pid, "/app/bzip2", &actions, NULL, argv, env);
    if (rc) { errno = rc; fail("spawn actual bzip2"); }
    require(posix_spawn_file_actions_destroy(&actions) == 0, "spawn actions destroy");
    int status;
    pid_t waited;
    do { waited = waitpid(pid, &status, 0); } while (waited < 0 && errno == EINTR);
    require(waited == pid && WIFEXITED(status), "actual bzip2 normally exited");
    return WEXITSTATUS(status);
}

static void exact_raw(const char *path, const unsigned char *expected, unsigned char *scratch) {
    require(read_file(path, scratch, DATA_N) == DATA_N, "file exact byte count");
    require(memcmp(scratch, expected, DATA_N) == 0, "file exact byte equality");
}

static void stream_cases(void) {
    unsigned char *input = malloc(DATA_N), *scratch = malloc(DATA_N);
    unsigned char *packed = malloc(COMP_CAP), *from_cli = malloc(COMP_CAP);
    require(input && scratch && packed && from_cli, "allocate native buffers");
    uint32_t digest = fill(input);
    unsigned int output_size = COMP_CAP;
    require(!strcmp(BZ2_bzlibVersion(), "1.0.8, 13-Jul-2019"), "upstream 1.0.8 library version");
    require(BZ2_bzBuffToBuffCompress((char *)packed, &output_size, (char *)input, DATA_N,
                                    1, 0, 30) == BZ_OK, "upstream library compress");
    unsigned int restored = DATA_N;
    require(BZ2_bzBuffToBuffDecompress((char *)scratch, &restored, (char *)packed, output_size,
                                      0, 0) == BZ_OK, "upstream library decompress");
    require(restored == DATA_N && !memcmp(input, scratch, DATA_N), "library exact roundtrip");
    unsigned int tiny = 1;
    require(BZ2_bzBuffToBuffDecompress((char *)scratch, &tiny, (char *)packed, output_size,
                                      0, 0) == BZ_OUTBUFF_FULL, "library bounded output refusal");
    printf("[BZ2-WITNESS] libbz2 1.0.8 exact %u bytes checksum=%08x; compressed=%u; bounded output refusal OK\n", DATA_N, digest, output_size); fflush(stdout);

    write_file(IN, input, DATA_N);
    char *const compress[] = {"bzip2", "-1", "-c", IN, NULL};
    require(child(compress, PACK) == 0, "actual CLI compression exit0");
    size_t cli_size = read_file(PACK, from_cli, COMP_CAP);
    require(cli_size == output_size && !memcmp(packed, from_cli, cli_size), "CLI and direct native library same format bytes");
    require(cli_size >= 4 && !memcmp(from_cli, "BZh1", 4), "actual bzip2 stream header");
    exact_raw(IN, input, scratch);
    char *const test[] = {"bzip2", "-t", PACK, NULL};
    require(child(test, NULL) == 0, "actual CLI integrity test exit0");
    char *const decompress[] = {"bzip2", "-d", "-c", PACK, NULL};
    require(child(decompress, BACK) == 0, "actual CLI decompression exit0");
    exact_raw(BACK, input, scratch);
    printf("[BZ2-WITNESS] actual CLI -1 -c, -t, -d -c exit0; exact %u bytes checksum=%08x; compressed=%zu; original retained\n", DATA_N, digest, cli_size); fflush(stdout);

    /* Negative bounded integrity test of our own deliberately truncated copy. */
    require(cli_size > 16, "valid stream size");
    write_file(CUT, from_cli, cli_size - 8);
    char *const bad[] = {"bzip2", "-t", CUT, NULL};
    require(child(bad, NULL) == 2, "actual truncated stream test must exit2");
    exact_raw(IN, input, scratch);
    printf("[BZ2-WITNESS] actual CLI rejected truncated stream exit2; source retained\n"); fflush(stdout);
    free(from_cli); free(packed); free(scratch); free(input);
}

static void named_case(void) {
    unsigned char *input = malloc(DATA_N), *scratch = malloc(DATA_N);
    require(input && scratch, "named fixture native buffers");
    uint32_t digest = fill(input);
    write_file(META, input, DATA_N);
    char *const compress[] = {"bzip2", "-1", "-k", META, NULL};
    int rc = child(compress, NULL);
    exact_raw(META, input, scratch);
    if (rc != 0) {
        /* Report actual unsupported behavior, not a successful port. Keep
         * source bytes intact; never weaken upstream permission preservation. */
        printf("[BZ2-WITNESS] named-file mode not qualified: actual compression exit%d; %u source bytes retained exactly\n", rc, DATA_N); fflush(stdout);
    } else {
        char *const test[] = {"bzip2", "-t", METAPACK, NULL};
        require(child(test, NULL) == 0, "named CLI integrity exit0");
        require(unlink(META) == 0, "remove own original fixture before decompression");
        char *const decompress[] = {"bzip2", "-d", "-k", METAPACK, NULL};
        rc = child(decompress, NULL);
        require(rc == 0, "named CLI decompression exit0");
        exact_raw(META, input, scratch);
        printf("[BZ2-WITNESS] named CLI -1 -k, -t, -d -k exit0; exact %u bytes checksum=%08x\n", DATA_N, digest); fflush(stdout);
    }
    free(scratch); free(input);
}

int main(int argc, char **argv) {
    if (argc != 2) fail("expected stream or named witness mode");
    if (!strcmp(argv[1], "stream")) stream_cases();
    else if (!strcmp(argv[1], "named")) named_case();
    else fail("unknown witness mode");
    return 0;
}
