/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Trial client of libssh 0.12.2 (2027-01-01). It takes the command line and writes the lines of the libssh2 client
 * src/plugins/sftp/test/hostile_packets.c, so matrix572.py and hostile_packets_server.py can drive both.
 *
 *   libssh_trial_client <port> <operation>[:option...] [key file [passphrase]]
 *   options: ka=<s> keepalive (an IGNORE message, libssh has no call for it), bye (2 s for the closing),
 *            kex=<list> key exchanges, nosha1 / sha1 (default nosha1: PUBLICKEY_ACCEPTED_TYPES without ssh-rsa)
 *   operation "big-up" / "big-down": BIG_SIZE bytes to / from the path in TC_REMOTE, user TC_USER
 * Exit: 0 heap sound, 1 not, 2 setup, 3 crash, 4 hang
 */
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <crtdbg.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <openssl/crypto.h>
#include <libssh/libssh.h>
#include <libssh/sftp.h>

static int TIMEOUT_MS = 4000, WATCHDOG_MS = 12000;
#define TRANSFER_SIZE 1000000
#define BIG_SIZE (200ll * 1000 * 1000)
#define TRANSFER_BYTE(i) ((char)((i) * 7 + ((i) >> 8)))

#define KEX "curve25519-sha256,curve25519-sha256@libssh.org,ecdh-sha2-nistp256,ecdh-sha2-nistp384,ecdh-sha2-nistp521," \
            "diffie-hellman-group-exchange-sha256,diffie-hellman-group16-sha512,diffie-hellman-group18-sha512," \
            "diffie-hellman-group14-sha256"
#define CIPHERS "chacha20-poly1305@openssh.com,aes256-gcm@openssh.com,aes128-gcm@openssh.com,aes256-ctr,aes192-ctr,aes128-ctr"
#define MACS "hmac-sha2-256,hmac-sha2-512,hmac-sha2-256-etm@openssh.com,hmac-sha2-512-etm@openssh.com"
#define HOSTKEYS "ecdsa-sha2-nistp256,ecdsa-sha2-nistp384,ecdsa-sha2-nistp521,rsa-sha2-256,rsa-sha2-512,ssh-ed25519"
#define KEYTYPES "ssh-ed25519,ecdsa-sha2-nistp256,ecdsa-sha2-nistp384,ecdsa-sha2-nistp521,rsa-sha2-512,rsa-sha2-256"

#ifdef GUARD
int guard_report(void);
#else
static int guard_report(void) { return 0; }
#endif
static const char* volatile g_stage = "start";
static ssh_session g_ses;
static sftp_session g_sftp;
static ULONGLONG g_t0;
static DWORD g_cpu0;

static LONG WINAPI on_crash(EXCEPTION_POINTERS* e)
{
    printf("[CRASH] exception %08lX at stage %s, image+%llx\n", e->ExceptionRecord->ExceptionCode, g_stage,
           (unsigned long long)((char*)e->ExceptionRecord->ExceptionAddress - (char*)GetModuleHandleW(NULL)));
    TerminateProcess(GetCurrentProcess(), 3);
    return EXCEPTION_EXECUTE_HANDLER;
}
static DWORD WINAPI watchdog(void* u)
{
    (void)u;
    Sleep(WATCHDOG_MS);
    printf("[HANG] still at stage %s after %d ms\n", g_stage, WATCHDOG_MS);
    TerminateProcess(GetCurrentProcess(), 4);
    return 0;
}
static DWORD cpu(void)
{
    FILETIME c, e, k, u;
    GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u);
    return (DWORD)(((((ULONGLONG)k.dwHighDateTime << 32) | k.dwLowDateTime) +
                    (((ULONGLONG)u.dwHighDateTime << 32) | u.dwLowDateTime)) / 10000);
}
static void begin(const char* n) { g_stage = n; g_t0 = GetTickCount64(); g_cpu0 = cpu(); }
static int end(int ok, int rc)
{
    unsigned long ms = (unsigned long)(GetTickCount64() - g_t0);
    if (ok)
        printf("STAGE %s ok\n", g_stage);
    else
        printf("STAGE %s fail %d %lu %s (code %d, sftp %d)\n", g_stage, rc, ms, ssh_get_error(g_ses),
               ssh_get_error_code(g_ses), g_sftp ? sftp_get_error(g_sftp) : -1);
    printf("CPU %s %lu\n", g_stage, (unsigned long)(cpu() - g_cpu0));
    return ok;
}

static volatile LONG g_osslLive;
static void* o_malloc(size_t n, const char* f, int l) { (void)f; (void)l; void* p = malloc(n); if (p) InterlockedIncrement(&g_osslLive); return p; }
static void* o_realloc(void* p, size_t n, const char* f, int l) { (void)f; (void)l; void* q = realloc(p, n); if (!p && q) InterlockedIncrement(&g_osslLive); return q; }
static void o_free(void* p, const char* f, int l) { (void)f; (void)l; if (p) InterlockedDecrement(&g_osslLive); free(p); }

/* pipelined read or write: `depth` requests of `chunk` bytes wait for their answers. Returns bytes or -1. */
static long long transfer(sftp_file h, int up, long long size, int chunk, int depth, int check, int* bad)
{
    sftp_aio q[64];
    char* buf = malloc(chunk);
    long long asked = 0, done = 0;
    int head = 0, n = 0, eof = 0, err = 0;
    while (buf != NULL && !err)
    {
        while (n < depth && !eof && (up ? asked < size : asked < size + chunk))
        {
            long long want = up && size - asked < chunk ? size - asked : chunk;
            if (up)
                for (long long i = 0; i < want; i++)
                    buf[i] = TRANSFER_BYTE(asked + i);
            ssize_t r = up ? sftp_aio_begin_write(h, buf, want, &q[(head + n) % 64])
                           : sftp_aio_begin_read(h, want, &q[(head + n) % 64]);
            if (r <= 0) { err = 1; break; }
            asked += r;
            n++;
        }
        if (n == 0)
            break;
        ssize_t r = up ? sftp_aio_wait_write(&q[head]) : sftp_aio_wait_read(&q[head], buf, chunk);
        head = (head + 1) % 64;
        n--;
        if (r < 0) { err = 1; break; }
        if (r == 0) { eof = 1; continue; }
        if (!up && check)
            for (ssize_t i = 0; i < r; i++)
                if (buf[i] != TRANSFER_BYTE(done + i)) { (*bad)++; break; }
        done += r;
    }
    for (; n > 0; n--, head = (head + 1) % 64)
        sftp_aio_free(q[head]);
    free(buf);
    return err ? -1 : done;
}

static SOCKET g_sock;
static DWORD WINAPI cancel(void* u) { (void)u; Sleep(1000); printf("CANCEL\n"); if (getenv("TC_CLOSE")) closesocket(g_sock); else shutdown(g_sock, SD_BOTH); return 0; }

static int put(sftp_session s, const char* path, unsigned long long at, const char* text)
{
    sftp_file h = sftp_open(s, path, O_WRONLY | O_CREAT, 0644);
    if (h == NULL) return -1;
    int rc = sftp_seek64(h, at);
    if (sftp_write(h, text, strlen(text)) != (ssize_t)strlen(text)) rc = -1;
    return sftp_close(h) != 0 ? -1 : rc;
}
static void show(sftp_session s, const char* path, unsigned long long at)
{
    char b[20] = {0};
    sftp_attributes a = sftp_stat(s, path);
    sftp_file h = sftp_open(s, path, O_RDONLY, 0);
    if (h) { sftp_seek64(h, at); sftp_read(h, b, sizeof(b) - 1); sftp_close(h); }
    printf("FILE %s size %llu text '%s'\n", path, a ? a->size : 0, b);
    sftp_attributes_free(a);
}

/* everything the plug-in does with names, attributes and offsets, in the folder TC_REMOTE of a real server */
static void real_op(sftp_session s)
{
    char a[300], b[300], l[300];
    const char* d = getenv("TC_REMOTE");
    sprintf_s(a, 300, "%s/a \xC4\x8D", d); sprintf_s(b, 300, "%s/b", d); sprintf_s(l, 300, "%s/link", d);
    begin("seek"); int rc = put(s, a, 5ull << 30, "far"); if (rc == 0) rc = put(s, b, 0, "old b"); end(rc == 0, rc);
    show(s, a, 5ull << 30);
    begin("rename-onto-existing"); rc = sftp_rename(s, a, b); end(rc == 0, rc); show(s, b, 5ull << 30);
    begin("symlink"); rc = sftp_symlink(s, "b", l); end(rc == 0, rc);
    char* t = sftp_readlink(s, l); printf("TARGET %s\n", t ? t : "?"); ssh_string_free_char(t);
    struct sftp_attributes_struct at = {0};
    at.flags = SSH_FILEXFER_ATTR_ACMODTIME | SSH_FILEXFER_ATTR_PERMISSIONS; at.mtime = at.atime = 1000000000; at.permissions = 0600;
    begin("setstat"); rc = sftp_setstat(s, b, &at); end(rc == 0, rc);
    begin("readdir");
    sftp_dir h = sftp_opendir(s, d); sftp_attributes e;
    while (h && (e = sftp_readdir(s, h)) != NULL) { printf("ENTRY %s flags %x mode %o mtime %u size %llu owner %s\n", e->name, e->flags, e->permissions, e->mtime, e->size, e->owner ? e->owner : "-"); sftp_attributes_free(e); }
    end(h && sftp_dir_eof(h), 0); sftp_closedir(h);
    begin("unlink"); rc = sftp_unlink(s, b) | sftp_unlink(s, l); end(rc == 0, rc);
}

static void sftp_op(const char* op)
{
    sftp_session s = g_sftp;
    int rc;
    if (!strcmp(op, "real")) { real_op(s); return; }
    if (!strcmp(op, "cancel")) { CloseHandle(CreateThread(NULL, 0, cancel, NULL, 0, NULL)); op = "mkdir"; }
    if (!strcmp(op, "readlink") || !strcmp(op, "realpath"))
    {
        begin(op);
        char* t = op[4] == 'l' ? sftp_readlink(s, "/link") : sftp_canonicalize_path(s, "/link");
        end(t != NULL, 0);
        if (t)
            printf("TARGET %zu %s\n", strlen(t), t);
        ssh_string_free_char(t);
    }
    else if (!strcmp(op, "symlink")) { begin(op); rc = sftp_symlink(s, "target", "/link"); end(rc == 0, rc); }
    else if (!strcmp(op, "stat"))
    {
        begin(op);
        sftp_attributes a = sftp_lstat(s, "/file");
        end(a != NULL, 0);
        sftp_attributes_free(a);
    }
    else if (!strcmp(op, "mkdir")) { begin(op); rc = sftp_mkdir(s, "/new", 0755); end(rc == 0, rc); }
    else if (!strcmp(op, "rename")) { begin(op); rc = sftp_rename(s, "/a", "/b"); end(rc == 0, rc); }
    else if (!strcmp(op, "readdir"))
    {
        begin("opendir");
        sftp_dir d = sftp_opendir(s, "/dir");
        if (!end(d != NULL, 0))
            return;
        begin("readdir");
        int count = 0;
        sftp_attributes a;
        while ((a = sftp_readdir(s, d)) != NULL) { count++; sftp_attributes_free(a); }
        end(sftp_dir_eof(d), 0);
        printf("ENTRIES %d\n", count);
        begin("closedir"); rc = sftp_closedir(d); end(rc == 0, rc);
    }
    else if (!strcmp(op, "read"))
    {
        char buf[1000];
        begin("open");
        sftp_file h = sftp_open(s, "/file", O_RDONLY, 0);
        if (!end(h != NULL, 0))
            return;
        begin("read");
        long long total = 0;
        while ((rc = (int)sftp_read(h, buf, sizeof(buf))) > 0) total += rc;
        end(rc == 0, rc);
        printf("BYTES %lld\n", total);
        begin("close"); rc = sftp_close(h); end(rc == 0, rc);
    }
    else if (!strncmp(op, "download", 8) || !strncmp(op, "upload", 6) || !strncmp(op, "big-", 4))
    {
        int big = op[0] == 'b', up = big ? op[4] == 'u' : op[0] == 'u', bad = 0;
        long long size = big ? BIG_SIZE : TRANSFER_SIZE;
        const char* path = big ? getenv("TC_REMOTE") : "/file";
        begin("open");
        sftp_file h = sftp_open(s, path, up ? O_WRONLY | O_CREAT : O_RDONLY, 0644);
        if (!end(h != NULL, 0))
            return;
        begin(up ? "upload" : "download");
        LARGE_INTEGER f, a, b;
        QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a);
        long long done = transfer(h, up, size, big ? 32000 : 30000, big ? 64 : 8, 1, &bad);
        QueryPerformanceCounter(&b);
        end(done == size && !bad, 0);
        double sec = (double)(b.QuadPart - a.QuadPart) / f.QuadPart;
        printf("BYTES %lld, bad reads %d, %.2f s, %.1f MB/s\n", done, bad, sec, done / sec / 1e6);
        begin("close"); rc = sftp_close(h); end(rc == 0, rc);
    }
}

int main(int argc, char** argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    if (argc < 3) return 2;
    char* op = argv[2];
    char* options = strchr(op, ':');
    if (options) *options++ = 0; else options = "";
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    SetUnhandledExceptionFilter(on_crash);
    _set_error_mode(_OUT_TO_STDERR);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
#ifdef _DEBUG
    for (int i = 0; i < _CRT_ERRCNT; i++) { _CrtSetReportMode(i, _CRTDBG_MODE_FILE); _CrtSetReportFile(i, _CRTDBG_FILE_STDOUT); }
#endif
    if (!strncmp(op, "big-", 4)) { WATCHDOG_MS = 110000; TIMEOUT_MS = 30000; }
    if (getenv("TC_WATCHDOG")) WATCHDOG_MS = atoi(getenv("TC_WATCHDOG"));
    CloseHandle(CreateThread(NULL, 0, watchdog, NULL, 0, NULL));
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) || CRYPTO_set_mem_functions(o_malloc, o_realloc, o_free) != 1 || ssh_init() != 0)
        return 2;
    const char* user = getenv("TC_USER") ? getenv("TC_USER") : "tctest";
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET; a.sin_port = htons((u_short)atoi(argv[1])); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    if (connect(s, (struct sockaddr*)&a, sizeof(a))) { printf("[setup] connect failed (%d)\n", WSAGetLastError()); return 2; }
    if (!strncmp(op, "upload", 6) || !strncmp(op, "download", 8))
    {
        int z = 2048;
        setsockopt(s, SOL_SOCKET, SO_SNDBUF, (char*)&z, sizeof(z)); setsockopt(s, SOL_SOCKET, SO_RCVBUF, (char*)&z, sizeof(z));
    }
    g_sock = s;
    u_long nb = 1; ioctlsocket(s, FIONBIO, &nb); /* as the plug-in */
    ssh_session ses = g_ses = ssh_new();
    if (!ses) return 2;
    if (getenv("TC_LOG")) { int v = atoi(getenv("TC_LOG")); ssh_options_set(ses, SSH_OPTIONS_LOG_VERBOSITY, &v); }
    bool no = false; int level = 0; (void)level;
    long sec = TIMEOUT_MS / 1000;
    const char* kex = strstr(options, "kex=") ? strstr(options, "kex=") + 4 : KEX;
    int bad = ssh_options_set(ses, SSH_OPTIONS_PROCESS_CONFIG, &no) | ssh_options_set(ses, SSH_OPTIONS_HOST, "127.0.0.1") |
              ssh_options_set(ses, SSH_OPTIONS_USER, user) | ssh_options_set(ses, SSH_OPTIONS_FD, &s) |
              ssh_options_set(ses, SSH_OPTIONS_TIMEOUT, &sec) | ssh_options_set(ses, SSH_OPTIONS_KEY_EXCHANGE, kex) |
              ssh_options_set(ses, SSH_OPTIONS_CIPHERS_C_S, CIPHERS) | ssh_options_set(ses, SSH_OPTIONS_CIPHERS_S_C, CIPHERS) |
              ssh_options_set(ses, SSH_OPTIONS_HMAC_C_S, MACS) | ssh_options_set(ses, SSH_OPTIONS_HMAC_S_C, MACS) |
              ssh_options_set(ses, SSH_OPTIONS_HOSTKEYS, HOSTKEYS) | ssh_options_set(ses, SSH_OPTIONS_KNOWNHOSTS, "NUL") |
              ssh_options_set(ses, SSH_OPTIONS_GLOBAL_KNOWNHOSTS, "NUL");
    if (!strstr(options, "sha1") || strstr(options, "nosha1"))
        bad |= ssh_options_set(ses, SSH_OPTIONS_PUBLICKEY_ACCEPTED_TYPES, KEYTYPES);
    if (bad) { printf("[setup] options: %s\n", ssh_get_error(ses)); return 2; }

    begin("handshake");
    int rc = ssh_connect(ses), ok = end(rc == SSH_OK, rc);
    if (ok)
    {
        ssh_key k = NULL;
        unsigned char* h = NULL; size_t hl = 0;
        ssh_get_server_publickey(ses, &k);
        ssh_get_publickey_hash(k, SSH_PUBLICKEY_HASH_SHA256, &h, &hl);
        printf("AGREED kex=%s hostkey=%s cipher=%s/%s mac=%s/%s hash=%zu\n", ssh_get_kex_algo(ses),
               ssh_key_type(k) == SSH_KEYTYPE_RSA ? "rsa-sha2-(256 or 512, no other is offered)" : ssh_key_type(k) == SSH_KEYTYPE_ED25519 ? "ssh-ed25519" : ssh_pki_key_ecdsa_name(k),
               ssh_get_cipher_out(ses), ssh_get_cipher_in(ses), ssh_get_hmac_out(ses), ssh_get_hmac_in(ses), hl);
        ssh_clean_pubkey_hash(&h);
        ssh_key_free(k);
    }
    if (ok && strcmp(op, "handshake"))
    {
        begin("login");
        if (!strcmp(op, "list"))
        {
            rc = ssh_userauth_none(ses, NULL);
            ok = end(rc == SSH_AUTH_DENIED && ssh_userauth_list(ses, NULL) != 0, rc);
            printf("METHODS %x\n", ssh_userauth_list(ses, NULL));
        }
        else if (!strcmp(op, "kbdint"))
        {
            int rounds = 0;
            while ((rc = ssh_userauth_kbdint(ses, NULL, NULL)) == SSH_AUTH_INFO && rounds++ < 20)
                for (int i = 0, n = ssh_userauth_kbdint_getnprompts(ses); i < n; i++)
                {
                    char echo;
                    printf("prompt %zu bytes\n", strlen(ssh_userauth_kbdint_getprompt(ses, i, &echo)));
                    ssh_userauth_kbdint_setanswer(ses, i, "tandem123");
                }
            ok = end(rc == SSH_AUTH_SUCCESS, rc);
        }
        else if (argc > 3)
        {
            static char text[65536];
            FILE* f = fopen(argv[3], "rb");
            if (!f) return 2;
            text[fread(text, 1, sizeof(text) - 1, f)] = 0; fclose(f);
            ssh_key k = NULL;
            /* without a passphrase nothing may ask for one */
            rc = ssh_pki_import_privkey_base64(text, argc > 4 ? argv[4] : NULL, NULL, NULL, &k);
            if (rc != SSH_OK) ok = end(0, -48);
            else { rc = ssh_userauth_publickey(ses, NULL, k); ok = end(rc == SSH_AUTH_SUCCESS, rc); }
            ssh_key_free(k);
        }
        else { rc = ssh_userauth_password(ses, NULL, "tandem123"); ok = end(rc == SSH_AUTH_SUCCESS, rc); }
        if (ok && strcmp(op, "list") && strcmp(op, "kbdint") && strcmp(op, "key") && strcmp(op, "login"))
        {
            begin("sftp");
            g_sftp = sftp_new(ses);
            rc = g_sftp ? sftp_init(g_sftp) : -1;
            if (end(rc == 0, rc))
            {
                if (strstr(options, "ka=")) ssh_send_ignore(ses, "");
                sftp_op(op);
            }
            begin("shutdown");
            if (strstr(options, "bye")) { long two = 2; ssh_options_set(ses, SSH_OPTIONS_TIMEOUT, &two); }
            sftp_free(g_sftp); g_sftp = NULL;
            end(1, 0);
        }
    }
    begin("free");
    ssh_disconnect(ses);
    ssh_free(ses);
    if (ssh_finalize()) printf("[BAD] finalize\n");
    OPENSSL_cleanup();
    printf("CPU free %lu, %llu ms\n", (unsigned long)(cpu() - g_cpu0), GetTickCount64() - g_t0);
    int crt = 1;
#ifdef _DEBUG
    crt = _CrtCheckMemory();
#endif
    int g = guard_report();
    printf("HEAP openssl=%ld crt=%s\n", g_osslLive, crt ? "sound" : "DAMAGED");
    TerminateProcess(GetCurrentProcess(), (g || g_osslLive || !crt) ? 1 : 0);
    return 1;
}
