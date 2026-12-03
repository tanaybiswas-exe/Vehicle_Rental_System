#define _CRT_SECURE_NO_WARNINGS
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <winhttp.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>
#include <ctype.h>
#include <time.h>

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "winhttp.lib")

#define DEFAULT_PORT 8080
#define DB_HOST "127.0.0.1"
#define DB_USER "root"
#define DB_PASS ""
#define DB_NAME "chakago_db"
#define DB_PORT 3306
#define MAX_REQ_SIZE (12 * 1024 * 1024)

#define NEON_CONN_STR "postgresql://neondb_owner:npg_V6UWqQLiB9Hj@ep-divine-star-be0orkwk-pooler.c-9.us-east-2.aws.neon.tech/neondb?sslmode=require&channel_binding=require"
#define NEON_HOST_W L"ep-divine-star-be0orkwk-pooler.c-9.us-east-2.aws.neon.tech"
#define NEON_PATH_W L"/sql"

static int SERVER_PORT = DEFAULT_PORT;
static char ADMIN_EMAIL[128] = "admin@rental.com";
static char ADMIN_PASS[128]  = "Admin@123";
static SOCKET g_db_sock = INVALID_SOCKET;
static char g_db_err[512] = {0};
static int g_neon_enabled = 1;
static int g_neon_tables_ready = 0;

static void log_msg(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
    fflush(stdout);
    fflush(stderr);
}

/* ================= DYNAMIC STRING BUILDER ================= */
typedef struct {
    char *data;
    size_t len;
    size_t cap;
} StrBuf;

static void sb_init(StrBuf *sb, size_t initial_cap) {
    sb->cap = initial_cap < 256 ? 256 : initial_cap;
    sb->data = (char *)malloc(sb->cap);
    sb->len = 0;
    if (sb->data) sb->data[0] = '\0';
}

static void sb_reserve(StrBuf *sb, size_t extra) {
    if (sb->len + extra + 1 <= sb->cap) return;
    while (sb->len + extra + 1 > sb->cap) sb->cap *= 2;
    sb->data = (char *)realloc(sb->data, sb->cap);
}

static void sb_append_n(StrBuf *sb, const char *s, size_t n) {
    if (!s || n == 0) return;
    sb_reserve(sb, n);
    memcpy(sb->data + sb->len, s, n);
    sb->len += n;
    sb->data[sb->len] = '\0';
}

static void sb_append(StrBuf *sb, const char *s) {
    if (!s) return;
    sb_append_n(sb, s, strlen(s));
}

static void sb_appendf(StrBuf *sb, const char *fmt, ...) {
    va_list args, args_copy;
    va_start(args, fmt);
    va_copy(args_copy, args);
    int needed = vsnprintf(NULL, 0, fmt, args);
    va_end(args);
    if (needed > 0) {
        sb_reserve(sb, (size_t)needed);
        vsnprintf(sb->data + sb->len, (size_t)needed + 1, fmt, args_copy);
        sb->len += (size_t)needed;
    }
    va_end(args_copy);
}

static void sb_append_json_str(StrBuf *sb, const char *s) {
    sb_append_n(sb, "\"", 1);
    if (s) {
        for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
            switch (*p) {
                case '\"': sb_append(sb, "\\\""); break;
                case '\\': sb_append(sb, "\\\\"); break;
                case '\b': sb_append(sb, "\\b"); break;
                case '\f': sb_append(sb, "\\f"); break;
                case '\n': sb_append(sb, "\\n"); break;
                case '\r': sb_append(sb, "\\r"); break;
                case '\t': sb_append(sb, "\\t"); break;
                default:
                    if (*p < 0x20) sb_appendf(sb, "\\u%04x", *p);
                    else sb_append_n(sb, (const char *)p, 1);
            }
        }
    }
    sb_append_n(sb, "\"", 1);
}

static void sb_free(StrBuf *sb) {
    free(sb->data);
    sb->data = NULL;
    sb->len = sb->cap = 0;
}

/* ================= NEON CLOUD POSTGRES OVER HTTPS (WINHTTP) ================= */
static int is_write_sql(const char *sql) {
    if (!sql) return 0;
    while (*sql && isspace((unsigned char)*sql)) sql++;
    return (_strnicmp(sql, "INSERT", 6) == 0 ||
            _strnicmp(sql, "UPDATE", 6) == 0 ||
            _strnicmp(sql, "DELETE", 6) == 0 ||
            _strnicmp(sql, "CREATE", 6) == 0 ||
            _strnicmp(sql, "ALTER",  5) == 0);
}

/* Adapts MySQL-specific SQL clauses to PostgreSQL-compatible SQL for Neon */
static char *mysql_to_pg_sql(const char *sql) {
    StrBuf sb;
    sb_init(&sb, strlen(sql) + 128);

    const char *p = sql;
    if (_strnicmp(p, "INSERT IGNORE INTO ", 19) == 0) {
        sb_append(&sb, "INSERT INTO ");
        p += 19;
    }

    const char *odku = strstr(p, " ON DUPLICATE KEY UPDATE ");
    if (!odku) odku = strstr(p, " on duplicate key update ");

    if (odku) {
        sb_append_n(&sb, p, (size_t)(odku - p));
        if (_strnicmp(p, "INSERT INTO vehicle_images", 26) == 0 ||
            _strnicmp(p, "INSERT IGNORE INTO vehicle_images", 33) == 0) {
            sb_append(&sb, " ON CONFLICT (vehicle_id) DO UPDATE SET images_joined = EXCLUDED.images_joined");
        } else if (_strnicmp(p, "INSERT INTO users", 17) == 0) {
            sb_append(&sb, " ON CONFLICT (email) DO NOTHING");
        } else if (_strnicmp(p, "INSERT INTO reviews", 19) == 0) {
            sb_append(&sb, " ON CONFLICT (rental_id) DO NOTHING");
        } else {
            sb_append(&sb, " ON CONFLICT DO NOTHING");
        }
    } else {
        sb_append(&sb, p);
        if (_strnicmp(sql, "INSERT IGNORE INTO ", 19) == 0) {
            sb_append(&sb, " ON CONFLICT DO NOTHING");
        }
    }

    /* Strip MySQL ENGINE=... clauses if present */
    char *engine_pos = strstr(sb.data, ") ENGINE=");
    if (engine_pos) {
        strcpy(engine_pos + 1, ";");
        sb.len = strlen(sb.data);
    }

    return sb.data;
}

static int neon_exec_raw(const char *pg_sql) {
    if (!g_neon_enabled || !pg_sql || !*pg_sql) return 0;

    StrBuf json_body;
    sb_init(&json_body, strlen(pg_sql) + 64);
    sb_append(&json_body, "{\"query\":");
    sb_append_json_str(&json_body, pg_sql);
    sb_append(&json_body, "}");

    HINTERNET hSession = WinHttpOpen(L"ChakaGo-C/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                     WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) { sb_free(&json_body); return 0; }

    WinHttpSetTimeouts(hSession, 4000, 4000, 6000, 6000);

    HINTERNET hConnect = WinHttpConnect(hSession, NEON_HOST_W, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) {
        WinHttpCloseHandle(hSession);
        sb_free(&json_body);
        return 0;
    }

    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"POST", NEON_PATH_W, NULL,
                                            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                            WINHTTP_FLAG_SECURE);
    if (!hRequest) {
        WinHttpCloseHandle(hConnect);
        WinHttpCloseHandle(hSession);
        sb_free(&json_body);
        return 0;
    }

    wchar_t conn_hdr[1024];
    MultiByteToWideChar(CP_UTF8, 0, NEON_CONN_STR, -1, conn_hdr, 1024);

    wchar_t hdrs[1200];
    _snwprintf(hdrs, 1200,
               L"Content-Type: application/json\r\n"
               L"Neon-Connection-String: %s\r\n",
               conn_hdr);

    BOOL ok = WinHttpSendRequest(hRequest, hdrs, (DWORD)-1L,
                                 json_body.data, (DWORD)json_body.len,
                                 (DWORD)json_body.len, 0);
    int success = 0;
    if (ok && WinHttpReceiveResponse(hRequest, NULL)) {
        DWORD status_code = 0;
        DWORD status_sz = sizeof(status_code);
        WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status_code, &status_sz, WINHTTP_NO_HEADER_INDEX);
        if (status_code >= 200 && status_code < 300) {
            success = 1;
        } else {
            log_msg("[NEON WARN] HTTP %lu on sync\n", (unsigned long)status_code);
        }
    }

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    sb_free(&json_body);
    return success;
}

static void neon_ensure_schema(void) {
    if (!g_neon_enabled || g_neon_tables_ready) return;

    const char *pg_tables[] = {
        "CREATE TABLE IF NOT EXISTS users ("
        " id SERIAL PRIMARY KEY,"
        " name VARCHAR(100) NOT NULL,"
        " email VARCHAR(100) NOT NULL UNIQUE,"
        " phone VARCHAR(30) NOT NULL,"
        " password VARCHAR(128) NOT NULL,"
        " sec_q VARCHAR(200) NOT NULL,"
        " sec_a VARCHAR(128) NOT NULL,"
        " failed_attempts INT DEFAULT 0"
        ");",

        "CREATE TABLE IF NOT EXISTS vehicles ("
        " id VARCHAR(20) PRIMARY KEY,"
        " name VARCHAR(100) NOT NULL,"
        " type VARCHAR(50) NOT NULL,"
        " price NUMERIC(10,2) NOT NULL,"
        " status VARCHAR(30) DEFAULT 'Available',"
        " seats VARCHAR(20) DEFAULT '4 Seats',"
        " transmission VARCHAR(20) DEFAULT 'Auto',"
        " fuel VARCHAR(20) DEFAULT 'Octane'"
        ");",

        "CREATE TABLE IF NOT EXISTS vehicle_images ("
        " vehicle_id VARCHAR(20) PRIMARY KEY,"
        " images_joined TEXT"
        ");",

        "CREATE TABLE IF NOT EXISTS rentals ("
        " rental_id VARCHAR(30) PRIMARY KEY,"
        " user_email VARCHAR(100) NOT NULL,"
        " vehicle_id VARCHAR(20) NOT NULL,"
        " vehicle_name VARCHAR(100) NOT NULL,"
        " start_date VARCHAR(30) NOT NULL,"
        " end_date VARCHAR(30) NOT NULL,"
        " total_cost NUMERIC(10,2) NOT NULL,"
        " payment_method VARCHAR(30) NOT NULL,"
        " status VARCHAR(20) DEFAULT 'Active',"
        " driver_mode VARCHAR(30) DEFAULT 'Self-Drive',"
        " pickup_loc VARCHAR(60) DEFAULT 'Ashulia',"
        " promo_code VARCHAR(30) DEFAULT 'None'"
        ");",

        "CREATE TABLE IF NOT EXISTS reviews ("
        " id SERIAL PRIMARY KEY,"
        " rental_id VARCHAR(30) NOT NULL UNIQUE,"
        " vehicle_id VARCHAR(20) NOT NULL,"
        " user_email VARCHAR(100) NOT NULL,"
        " rating INT NOT NULL,"
        " comment TEXT"
        ");",

        "CREATE TABLE IF NOT EXISTS activity_log ("
        " id SERIAL PRIMARY KEY,"
        " created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,"
        " action VARCHAR(60),"
        " details VARCHAR(255)"
        ");"
    };

    int all_ok = 1;
    for (int i = 0; i < 6; i++) {
        if (!neon_exec_raw(pg_tables[i])) {
            all_ok = 0;
            break;
        }
    }
    if (all_ok) {
        neon_exec_raw(
            "INSERT INTO vehicles (id, name, type, price, status, seats, transmission, fuel) VALUES "
            "('V101', 'Toyota Corolla', 'Sedan', 3500.00, 'Available', '4 Seats', 'Auto', 'Octane'),"
            "('V102', 'Honda Civic', 'Sedan', 4200.00, 'Available', '4 Seats', 'Auto', 'Octane'),"
            "('V103', 'Mitsubishi Pajero', 'SUV', 7500.00, 'Available', '7 Seats', 'Auto', 'Diesel'),"
            "('V104', 'Yamaha R15', 'Bike', 1500.00, 'Available', '2 Seats', 'Manual', 'Octane') "
            "ON CONFLICT (id) DO NOTHING;");
        g_neon_tables_ready = 1;
        log_msg("[NEON OK] Connected & synced schema to Neon PostgreSQL!\n");
    } else {
        log_msg("[NEON INFO] Neon sync skipped/offline; local MySQL remains active.\n");
    }
}

static void neon_sync_if_write(const char *mysql_sql) {
    if (!g_neon_enabled || !is_write_sql(mysql_sql)) return;
    if (!g_neon_tables_ready) neon_ensure_schema();
    char *pg_sql = mysql_to_pg_sql(mysql_sql);
    neon_exec_raw(pg_sql);
    free(pg_sql);
}

/* ================= SHA-1 FOR MYSQL NATIVE PASSWORD ================= */
static uint32_t rol32(uint32_t v, int b) { return (v << b) | (v >> (32 - b)); }

static void sha1_bytes(const uint8_t *data, size_t len, uint8_t out[20]) {
    uint32_t h0 = 0x67452301U, h1 = 0xEFCDAB89U, h2 = 0x98BADCFEU, h3 = 0x10325476U, h4 = 0xC3D2E1F0U;
    size_t new_len = len + 1;
    while (new_len % 64 != 56) new_len++;
    uint8_t *msg = (uint8_t *)calloc(new_len + 8, 1);
    memcpy(msg, data, len);
    msg[len] = 0x80;
    uint64_t bit_len = (uint64_t)len * 8ULL;
    for (int i = 0; i < 8; i++) msg[new_len + 7 - i] = (uint8_t)((bit_len >> (i * 8)) & 0xFF);

    for (size_t off = 0; off < new_len + 8; off += 64) {
        uint32_t w[80];
        for (int i = 0; i < 16; i++) {
            w[i] = ((uint32_t)msg[off + i*4] << 24) | ((uint32_t)msg[off + i*4 + 1] << 16) |
                   ((uint32_t)msg[off + i*4 + 2] << 8)  | ((uint32_t)msg[off + i*4 + 3]);
        }
        for (int i = 16; i < 80; i++) w[i] = rol32(w[i-3] ^ w[i-8] ^ w[i-14] ^ w[i-16], 1);
        uint32_t a = h0, b = h1, c = h2, d = h3, e = h4;
        for (int i = 0; i < 80; i++) {
            uint32_t f, k;
            if (i < 20)      { f = (b & c) | ((~b) & d); k = 0x5A827999U; }
            else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1U; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDCU; }
            else             { f = b ^ c ^ d; k = 0xCA62C1D6U; }
            uint32_t temp = rol32(a, 5) + f + e + k + w[i];
            e = d; d = c; c = rol32(b, 30); b = a; a = temp;
        }
        h0 += a; h1 += b; h2 += c; h3 += d; h4 += e;
    }
    free(msg);
    uint32_t hs[5] = { h0, h1, h2, h3, h4 };
    for (int i = 0; i < 5; i++) {
        out[i*4]     = (uint8_t)((hs[i] >> 24) & 0xFF);
        out[i*4 + 1] = (uint8_t)((hs[i] >> 16) & 0xFF);
        out[i*4 + 2] = (uint8_t)((hs[i] >> 8)  & 0xFF);
        out[i*4 + 3] = (uint8_t)(hs[i] & 0xFF);
    }
}

static void mysql_scramble_native(const char *pass, const uint8_t scramble[20], uint8_t token[20]) {
    if (!pass || !*pass) { memset(token, 0, 20); return; }
    uint8_t h1[20], h2[20], mix[40], h3[20];
    sha1_bytes((const uint8_t *)pass, strlen(pass), h1);
    sha1_bytes(h1, 20, h2);
    memcpy(mix, scramble, 20);
    memcpy(mix + 20, h2, 20);
    sha1_bytes(mix, 40, h3);
    for (int i = 0; i < 20; i++) token[i] = h1[i] ^ h3[i];
}

/* ================= PURE C MYSQL WIRE CLIENT ================= */
typedef struct {
    int cols;
    int rows;
    char ***data;
} MyResultSet;

static void mysql_rs_free(MyResultSet *rs) {
    if (!rs) return;
    for (int r = 0; r < rs->rows; r++) {
        for (int c = 0; c < rs->cols; c++) free(rs->data[r][c]);
        free(rs->data[r]);
    }
    free(rs->data);
    free(rs);
}

static int recv_exact(SOCKET s, uint8_t *buf, size_t len) {
    size_t got = 0;
    while (got < len) {
        int n = recv(s, (char *)(buf + got), (int)(len - got), 0);
        if (n <= 0) return 0;
        got += (size_t)n;
    }
    return 1;
}

static int send_mysql_pkt(SOCKET s, uint8_t seq, const uint8_t *payload, size_t plen) {
    uint8_t *pkt = (uint8_t *)malloc(plen + 4);
    pkt[0] = (uint8_t)(plen & 0xFF);
    pkt[1] = (uint8_t)((plen >> 8) & 0xFF);
    pkt[2] = (uint8_t)((plen >> 16) & 0xFF);
    pkt[3] = seq;
    if (plen > 0) memcpy(pkt + 4, payload, plen);
    size_t sent = 0, total = plen + 4;
    while (sent < total) {
        int n = send(s, (const char *)(pkt + sent), (int)(total - sent), 0);
        if (n <= 0) { free(pkt); return 0; }
        sent += (size_t)n;
    }
    free(pkt);
    return 1;
}

static int recv_mysql_pkt(SOCKET s, uint8_t *seq_out, uint8_t **payload_out, size_t *plen_out) {
    uint8_t hdr[4];
    if (!recv_exact(s, hdr, 4)) return 0;
    size_t plen = (size_t)hdr[0] | ((size_t)hdr[1] << 8) | ((size_t)hdr[2] << 16);
    if (seq_out) *seq_out = hdr[3];
    uint8_t *buf = (uint8_t *)malloc(plen + 1);
    if (plen > 0 && !recv_exact(s, buf, plen)) { free(buf); return 0; }
    buf[plen] = 0;
    *payload_out = buf;
    *plen_out = plen;
    return 1;
}

static uint64_t read_lenenc_int(const uint8_t *p, size_t *idx, size_t max_len) {
    if (*idx >= max_len) return 0;
    uint8_t b = p[(*idx)++];
    if (b < 0xFB) return b;
    if (b == 0xFC && *idx + 2 <= max_len) {
        uint64_t v = (uint64_t)p[*idx] | ((uint64_t)p[*idx+1] << 8);
        *idx += 2; return v;
    }
    if (b == 0xFD && *idx + 3 <= max_len) {
        uint64_t v = (uint64_t)p[*idx] | ((uint64_t)p[*idx+1] << 8) | ((uint64_t)p[*idx+2] << 16);
        *idx += 3; return v;
    }
    if (b == 0xFE && *idx + 8 <= max_len) {
        uint64_t v = 0;
        for (int i = 0; i < 8; i++) v |= ((uint64_t)p[*idx + i] << (i * 8));
        *idx += 8; return v;
    }
    return 0;
}

static char *read_lenenc_str(const uint8_t *p, size_t *idx, size_t max_len) {
    if (*idx >= max_len) return _strdup("");
    if (p[*idx] == 0xFB) { (*idx)++; return _strdup(""); }
    size_t slen = (size_t)read_lenenc_int(p, idx, max_len);
    if (*idx + slen > max_len) slen = max_len - *idx;
    char *out = (char *)malloc(slen + 1);
    memcpy(out, p + *idx, slen);
    out[slen] = '\0';
    *idx += slen;
    return out;
}

static void db_close_sock(void) {
    if (g_db_sock != INVALID_SOCKET) {
        closesocket(g_db_sock);
        g_db_sock = INVALID_SOCKET;
    }
}

static int db_connect_wire(const char *select_db_name) {
    db_close_sock();
    SOCKET s = socket(AF_INET, SOCK_STREAM, 0);
    if (s == INVALID_SOCKET) { snprintf(g_db_err, sizeof(g_db_err), "Socket error"); return 0; }

    DWORD tv = 5000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tv, sizeof(tv));
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&tv, sizeof(tv));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons((unsigned short)DB_PORT);
    addr.sin_addr.s_addr = inet_addr(DB_HOST);

    if (connect(s, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        closesocket(s);
        snprintf(g_db_err, sizeof(g_db_err), "Cannot connect to MySQL at %s:%d (Start MySQL in XAMPP)", DB_HOST, DB_PORT);
        return 0;
    }

    uint8_t seq = 0, *pkt = NULL;
    size_t plen = 0;
    if (!recv_mysql_pkt(s, &seq, &pkt, &plen) || plen == 0 || pkt[0] == 0xFF) {
        snprintf(g_db_err, sizeof(g_db_err), "Invalid MySQL handshake packet");
        free(pkt); closesocket(s); return 0;
    }

    size_t pos = 1;
    while (pos < plen && pkt[pos] != 0) pos++;
    if (pos < plen) pos++;
    if (pos + 4 + 8 + 1 + 2 > plen) { free(pkt); closesocket(s); return 0; }
    pos += 4;
    uint8_t scramble[20];
    memcpy(scramble, pkt + pos, 8);
    pos += 8 + 1 + 2;
    if (pos < plen) pos++;
    if (pos + 2 <= plen) pos += 2;
    if (pos + 2 <= plen) pos += 2;
    uint8_t auth_len = (pos < plen) ? pkt[pos++] : 0;
    pos += 10;
    if (auth_len > 12 && pos + 12 <= plen) memcpy(scramble + 8, pkt + pos, 12);
    else memset(scramble + 8, 0, 12);
    free(pkt);

    uint8_t auth_token[20];
    mysql_scramble_native(DB_PASS, scramble, auth_token);

    uint32_t caps = 0x00000200U | 0x00008000U | (select_db_name && *select_db_name ? 0x00000008U : 0U);
    StrBuf req;
    sb_init(&req, 256);
    uint8_t cap_bytes[4] = { (uint8_t)(caps & 0xFF), (uint8_t)((caps>>8)&0xFF), (uint8_t)((caps>>16)&0xFF), (uint8_t)((caps>>24)&0xFF) };
    sb_append_n(&req, (const char *)cap_bytes, 4);
    uint8_t max_pkt[4] = { 0x00, 0x00, 0x00, 0x01 };
    sb_append_n(&req, (const char *)max_pkt, 4);
    uint8_t cs = 33;
    sb_append_n(&req, (const char *)&cs, 1);
    uint8_t z23[23] = {0};
    sb_append_n(&req, (const char *)z23, 23);
    sb_append(&req, DB_USER);
    sb_append_n(&req, "\0", 1);

    if (DB_PASS && *DB_PASS) {
        uint8_t tlen = 20;
        sb_append_n(&req, (const char *)&tlen, 1);
        sb_append_n(&req, (const char *)auth_token, 20);
    } else {
        uint8_t z0 = 0;
        sb_append_n(&req, (const char *)&z0, 1);
    }

    if (select_db_name && *select_db_name) {
        sb_append(&req, select_db_name);
        sb_append_n(&req, "\0", 1);
    }

    int ok_sent = send_mysql_pkt(s, (uint8_t)(seq + 1), (const uint8_t *)req.data, req.len);
    sb_free(&req);
    if (!ok_sent) { closesocket(s); return 0; }

    uint8_t rseq = 0, *rpkt = NULL;
    size_t rplen = 0;
    if (!recv_mysql_pkt(s, &rseq, &rpkt, &rplen) || rplen == 0) { free(rpkt); closesocket(s); return 0; }

    if (rpkt[0] == 0x00) {
        free(rpkt);
        g_db_sock = s;
        return 1;
    } else if (rpkt[0] == 0xFF) {
        size_t msg_off = (rplen > 3) ? 3 : 1;
        snprintf(g_db_err, sizeof(g_db_err), "MySQL Auth Error: %s", (char *)(rpkt + msg_off));
        free(rpkt); closesocket(s); return 0;
    } else {
        free(rpkt);
        if (DB_PASS && *DB_PASS) send_mysql_pkt(s, (uint8_t)(rseq + 1), auth_token, 20);
        else send_mysql_pkt(s, (uint8_t)(rseq + 1), (const uint8_t *)"", 0);
        if (!recv_mysql_pkt(s, &rseq, &rpkt, &rplen) || rplen == 0 || rpkt[0] != 0x00) {
            snprintf(g_db_err, sizeof(g_db_err), "MySQL auth switch failed");
            free(rpkt); closesocket(s); return 0;
        }
        free(rpkt);
        g_db_sock = s;
        return 1;
    }
}

static int db_exec(const char *sql, MyResultSet **out_rs) {
    if (out_rs) *out_rs = NULL;
    if (g_db_sock == INVALID_SOCKET && !db_connect_wire(DB_NAME)) return 0;

    size_t qlen = strlen(sql);
    uint8_t *cmd = (uint8_t *)malloc(qlen + 1);
    cmd[0] = 0x03;
    memcpy(cmd + 1, sql, qlen);

    if (!send_mysql_pkt(g_db_sock, 0, cmd, qlen + 1)) {
        free(cmd);
        if (!db_connect_wire(DB_NAME)) return 0;
        cmd = (uint8_t *)malloc(qlen + 1);
        cmd[0] = 0x03;
        memcpy(cmd + 1, sql, qlen);
        if (!send_mysql_pkt(g_db_sock, 0, cmd, qlen + 1)) { free(cmd); return 0; }
    }
    free(cmd);

    uint8_t seq = 0, *pkt = NULL;
    size_t plen = 0;
    if (!recv_mysql_pkt(g_db_sock, &seq, &pkt, &plen) || plen == 0) {
        free(pkt);
        snprintf(g_db_err, sizeof(g_db_err), "Empty/timeout response from MySQL");
        return 0;
    }

    if (pkt[0] == 0xFF) {
        size_t off = (plen > 3) ? 3 : 1;
        snprintf(g_db_err, sizeof(g_db_err), "MySQL Error: %s", (char *)(pkt + off));
        free(pkt);
        return 0;
    }

    if (pkt[0] == 0x00) {
        free(pkt);
        neon_sync_if_write(sql);
        return 1;
    }

    size_t idx = 0;
    int ncols = (int)read_lenenc_int(pkt, &idx, plen);
    free(pkt);

    for (int c = 0; c < ncols; c++) {
        if (!recv_mysql_pkt(g_db_sock, &seq, &pkt, &plen)) return 0;
        free(pkt);
    }

    int saw_initial_eof = 0;
    MyResultSet *rs = (MyResultSet *)calloc(1, sizeof(MyResultSet));
    rs->cols = ncols;
    int cap_rows = 16;
    rs->data = (char ***)malloc((size_t)cap_rows * sizeof(char **));

    while (recv_mysql_pkt(g_db_sock, &seq, &pkt, &plen)) {
        if (plen == 0) { free(pkt); break; }
        if (pkt[0] == 0xFE && plen < 9) {
            free(pkt);
            if (!saw_initial_eof && rs->rows == 0) { saw_initial_eof = 1; continue; }
            break;
        }
        if (pkt[0] == 0xFF) { free(pkt); break; }

        if (rs->rows >= cap_rows) {
            cap_rows *= 2;
            rs->data = (char ***)realloc(rs->data, (size_t)cap_rows * sizeof(char **));
        }
        rs->data[rs->rows] = (char **)calloc((size_t)ncols, sizeof(char *));
        size_t ridx = 0;
        for (int c = 0; c < ncols; c++) rs->data[rs->rows][c] = read_lenenc_str(pkt, &ridx, plen);
        rs->rows++;
        free(pkt);
    }

    if (out_rs) *out_rs = rs;
    else mysql_rs_free(rs);
    return 1;
}

static char *sql_escape_alloc(const char *src) {
    if (!src) src = "";
    size_t len = strlen(src);
    char *esc = (char *)malloc(len * 2 + 1);
    size_t j = 0;
    for (size_t i = 0; i < len; i++) {
        char c = src[i];
        if (c == '\'' || c == '\\' || c == '\"') esc[j++] = '\\';
        esc[j++] = c;
    }
    esc[j] = '\0';
    return esc;
}

static int db_init(void) {
    log_msg("[1/4] Connecting to XAMPP MySQL at %s:%d...\n", DB_HOST, DB_PORT);
    if (!db_connect_wire(NULL)) {
        log_msg("[DB ERROR] %s\n", g_db_err);
        return 0;
    }
    log_msg("[2/4] Creating database '%s' if not exists...\n", DB_NAME);
    char qdb[128];
    snprintf(qdb, sizeof(qdb), "CREATE DATABASE IF NOT EXISTS %s CHARACTER SET utf8mb4 COLLATE utf8mb4_unicode_ci", DB_NAME);
    if (!db_exec(qdb, NULL)) {
        log_msg("[DB ERROR] %s\n", g_db_err);
        return 0;
    }
    if (!db_connect_wire(DB_NAME)) {
        log_msg("[DB ERROR] %s\n", g_db_err);
        return 0;
    }

    log_msg("[3/4] Creating tables...\n");
    const char *schema[] = {
        "CREATE TABLE IF NOT EXISTS users ("
        " id INT AUTO_INCREMENT PRIMARY KEY,"
        " name VARCHAR(100) NOT NULL,"
        " email VARCHAR(100) NOT NULL UNIQUE,"
        " phone VARCHAR(30) NOT NULL,"
        " password VARCHAR(128) NOT NULL,"
        " sec_q VARCHAR(200) NOT NULL,"
        " sec_a VARCHAR(128) NOT NULL,"
        " failed_attempts INT DEFAULT 0"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;",

        "CREATE TABLE IF NOT EXISTS vehicles ("
        " id VARCHAR(20) PRIMARY KEY,"
        " name VARCHAR(100) NOT NULL,"
        " type VARCHAR(50) NOT NULL,"
        " price DECIMAL(10,2) NOT NULL,"
        " status VARCHAR(30) DEFAULT 'Available',"
        " seats VARCHAR(20) DEFAULT '4 Seats',"
        " transmission VARCHAR(20) DEFAULT 'Auto',"
        " fuel VARCHAR(20) DEFAULT 'Octane'"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;",

        "CREATE TABLE IF NOT EXISTS vehicle_images ("
        " vehicle_id VARCHAR(20) PRIMARY KEY,"
        " images_joined LONGTEXT"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;",

        "CREATE TABLE IF NOT EXISTS rentals ("
        " rental_id VARCHAR(30) PRIMARY KEY,"
        " user_email VARCHAR(100) NOT NULL,"
        " vehicle_id VARCHAR(20) NOT NULL,"
        " vehicle_name VARCHAR(100) NOT NULL,"
        " start_date VARCHAR(30) NOT NULL,"
        " end_date VARCHAR(30) NOT NULL,"
        " total_cost DECIMAL(10,2) NOT NULL,"
        " payment_method VARCHAR(30) NOT NULL,"
        " status VARCHAR(20) DEFAULT 'Active',"
        " driver_mode VARCHAR(30) DEFAULT 'Self-Drive',"
        " pickup_loc VARCHAR(60) DEFAULT 'Ashulia',"
        " promo_code VARCHAR(30) DEFAULT 'None'"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;",

        "CREATE TABLE IF NOT EXISTS reviews ("
        " id INT AUTO_INCREMENT PRIMARY KEY,"
        " rental_id VARCHAR(30) NOT NULL UNIQUE,"
        " vehicle_id VARCHAR(20) NOT NULL,"
        " user_email VARCHAR(100) NOT NULL,"
        " rating INT NOT NULL,"
        " comment TEXT"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;",

        "CREATE TABLE IF NOT EXISTS activity_log ("
        " id INT AUTO_INCREMENT PRIMARY KEY,"
        " created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,"
        " action VARCHAR(60),"
        " details VARCHAR(255)"
        ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4;"
    };

    for (int i = 0; i < 6; i++) {
        if (!db_exec(schema[i], NULL)) {
            log_msg("[DB SCHEMA ERROR] Table #%d failed: %s\n", i + 1, g_db_err);
            return 0;
        }
    }

    log_msg("[4/4] Seeding default vehicles if empty...\n");
    MyResultSet *cnt_rs = NULL;
    if (db_exec("SELECT COUNT(*) FROM vehicles", &cnt_rs) && cnt_rs) {
        if (cnt_rs->rows > 0 && atoi(cnt_rs->data[0][0]) == 0) {
            db_exec(
                "INSERT IGNORE INTO vehicles (id, name, type, price, status, seats, transmission, fuel) VALUES "
                "('V101', 'Toyota Corolla', 'Sedan', 3500.00, 'Available', '4 Seats', 'Auto', 'Octane'),"
                "('V102', 'Honda Civic', 'Sedan', 4200.00, 'Available', '4 Seats', 'Auto', 'Octane'),"
                "('V103', 'Mitsubishi Pajero', 'SUV', 7500.00, 'Available', '7 Seats', 'Auto', 'Diesel'),"
                "('V104', 'Yamaha R15', 'Bike', 1500.00, 'Available', '2 Seats', 'Manual', 'Octane')", NULL);
        }
        mysql_rs_free(cnt_rs);
    }

    log_msg("[OK] MySQL '%s' ready with all tables!\n", DB_NAME);
    neon_ensure_schema();
    return 1;
}

static void log_activity(const char *action, const char *details) {
    char *ea = sql_escape_alloc(action);
    char *ed = sql_escape_alloc(details);
    StrBuf q;
    sb_init(&q, 256);
    sb_appendf(&q, "INSERT INTO activity_log (action, details) VALUES ('%s', '%s')", ea, ed);
    db_exec(q.data, NULL);
    sb_free(&q);
    free(ea); free(ed);
}

/* ================= HELPERS & FORM/JSON/MULTIPART PARSER ================= */
static void hash_secret(const char *input, char *out, size_t out_size) {
    unsigned long long hash = 1469598103934665603ULL;
    const char *salt = "ChakaGo#2026$Salt";
    for (const unsigned char *p = (const unsigned char *)salt; *p; p++) { hash ^= *p; hash *= 1099511628211ULL; }
    for (const unsigned char *p = (const unsigned char *)input; *p; p++) { hash ^= *p; hash *= 1099511628211ULL; }
    snprintf(out, out_size, "%016llx", hash);
}

static void trim_whitespace(char *s) {
    if (!s) return;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
    size_t start = 0;
    while (s[start] && isspace((unsigned char)s[start])) start++;
    if (start > 0) memmove(s, s + start, len - start + 1);
}

static void load_config(void) {
    FILE *f = fopen("config.txt", "r");
    if (!f) return;
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (strncmp(line, "PORT=", 5) == 0) SERVER_PORT = atoi(line + 5);
        else if (strncmp(line, "ADMIN_EMAIL=", 12) == 0) strncpy(ADMIN_EMAIL, line + 12, sizeof(ADMIN_EMAIL) - 1);
        else if (strncmp(line, "ADMIN_PASS=", 11) == 0) strncpy(ADMIN_PASS, line + 11, sizeof(ADMIN_PASS) - 1);
        else if (strncmp(line, "NEON_SYNC=", 10) == 0) g_neon_enabled = atoi(line + 10) ? 1 : 0;
    }
    fclose(f);
}

static int parse_date_days(const char *date_str) {
    int y = 0, m = 0, d = 0;
    if (sscanf(date_str, "%d-%d-%d", &y, &m, &d) != 3) return -1;
    struct tm t;
    memset(&t, 0, sizeof(t));
    t.tm_year = y - 1900; t.tm_mon = m - 1; t.tm_mday = d; t.tm_hour = 12;
    time_t ts = mktime(&t);
    if (ts == (time_t)-1) return -1;
    return (int)(ts / 86400);
}

static void url_decode(const char *src, char *dst, size_t max_len) {
    size_t i = 0;
    while (*src && i + 1 < max_len) {
        if (*src == '%' && isxdigit((unsigned char)src[1]) && isxdigit((unsigned char)src[2])) {
            char hex[3] = { src[1], src[2], 0 };
            dst[i++] = (char)strtol(hex, NULL, 16);
            src += 3;
        } else if (*src == '+') { dst[i++] = ' '; src++; }
        else dst[i++] = *src++;
    }
    dst[i] = '\0';
}

static char *normalize_http_body(const char *headers, const char *raw_body, size_t raw_len) {
    int is_chunked = 0;
    if (headers) {
        const char *p = headers;
        while (*p) {
            if (_strnicmp(p, "Transfer-Encoding:", 18) == 0) {
                if (strstr(p, "chunked") || strstr(p, "CHUNKED")) is_chunked = 1;
                break;
            }
            const char *eol = strstr(p, "\r\n");
            if (!eol) break;
            p = eol + 2;
        }
    }

    if (!is_chunked) {
        char *copy = (char *)malloc(raw_len + 1);
        if (raw_len > 0) memcpy(copy, raw_body, raw_len);
        copy[raw_len] = '\0';
        return copy;
    }

    StrBuf out;
    sb_init(&out, raw_len + 1);
    const char *p = raw_body;
    const char *end = raw_body + raw_len;
    while (p < end) {
        unsigned long chunk_sz = strtoul(p, (char **)&p, 16);
        while (p < end && *p != '\n') p++;
        if (p < end && *p == '\n') p++;
        if (chunk_sz == 0) break;
        size_t avail = (size_t)(end - p);
        size_t take = ((size_t)chunk_sz < avail) ? (size_t)chunk_sz : avail;
        sb_append_n(&out, p, take);
        p += take;
        while (p < end && (*p == '\r' || *p == '\n')) p++;
    }
    return out.data;
}

static int get_query_param(const char *query, const char *key, char *out, size_t out_size) {
    out[0] = '\0';
    if (!query || !*query || !key || !*key) return 0;
    const char *p = query;
    while (*p) {
        const char *amp = strchr(p, '&');
        size_t seg_len = amp ? (size_t)(amp - p) : strlen(p);
        const char *eq = memchr(p, '=', seg_len);
        if (eq) {
            size_t raw_klen = (size_t)(eq - p);
            char *raw_k = (char *)malloc(raw_klen + 1);
            memcpy(raw_k, p, raw_klen);
            raw_k[raw_klen] = '\0';

            char *dec_k = (char *)malloc(raw_klen + 1);
            url_decode(raw_k, dec_k, raw_klen + 1);
            free(raw_k);
            trim_whitespace(dec_k);

            int matched = (_stricmp(dec_k, key) == 0);
            free(dec_k);

            if (matched) {
                const char *val = eq + 1;
                size_t vlen = (size_t)((p + seg_len) - val);
                char *tmp = (char *)malloc(vlen + 1);
                memcpy(tmp, val, vlen);
                tmp[vlen] = '\0';
                url_decode(tmp, out, out_size);
                free(tmp);
                return 1;
            }
        }
        if (!amp) break;
        p = amp + 1;
    }
    return 0;
}

static const char *skip_json_string(const char *p) {
    if (!p || *p != '\"') return p;
    p++;
    while (*p) {
        if (*p == '\\' && p[1]) { p += 2; continue; }
        if (*p == '\"') return p + 1;
        p++;
    }
    return p;
}

static const char *find_json_key(const char *json, const char *key) {
    if (!json || !key) return NULL;
    const char *p = json;
    while (*p) {
        if (*p == '\"') {
            const char *s_start = p + 1;
            const char *after_str = skip_json_string(p);
            size_t slen = (size_t)((after_str > s_start && after_str[-1] == '\"') ? (after_str - 1 - s_start) : 0);
            const char *scan = after_str;
            while (*scan && isspace((unsigned char)*scan)) scan++;
            if (slen == strlen(key) && strncmp(s_start, key, slen) == 0 && *scan == ':') {
                scan++;
                while (*scan && isspace((unsigned char)*scan)) scan++;
                return scan;
            }
            p = after_str;
        } else {
            p++;
        }
    }
    return NULL;
}

static int json_get_str(const char *json, const char *key, char *out, size_t out_size) {
    out[0] = '\0';
    const char *p = find_json_key(json, key);
    if (!p) return 0;
    if (*p != '\"') {
        if (strncmp(p, "null", 4) == 0) return 0;
        size_t i = 0;
        while (*p && *p != ',' && *p != '}' && i + 1 < out_size) {
            if (!isspace((unsigned char)*p)) out[i++] = *p;
            p++;
        }
        out[i] = '\0';
        return i > 0;
    }
    p++;
    size_t i = 0;
    while (*p && *p != '\"' && i + 1 < out_size) {
        if (*p == '\\' && p[1]) {
            p++;
            switch (*p) {
                case 'n': out[i++] = '\n'; break;
                case 'r': out[i++] = '\r'; break;
                case 't': out[i++] = '\t'; break;
                case '\"': out[i++] = '\"'; break;
                case '\\': out[i++] = '\\'; break;
                case '/': out[i++] = '/'; break;
                default: out[i++] = *p; break;
            }
            p++;
        } else {
            out[i++] = *p++;
        }
    }
    out[i] = '\0';
    trim_whitespace(out);
    return 1;
}

static int body_get_str(const char *body, const char *key, char *out, size_t out_size) {
    out[0] = '\0';
    if (!body || !*body || !key || !*key) return 0;

    const char *scan = body;
    while (*scan && isspace((unsigned char)*scan)) scan++;

    if (*scan == '{') {
        return json_get_str(scan, key, out, out_size);
    }

    if (strncmp(scan, "--", 2) == 0 && strstr(scan, "Content-Disposition:")) {
        char needle1[128], needle2[128];
        snprintf(needle1, sizeof(needle1), "name=\"%s\"", key);
        snprintf(needle2, sizeof(needle2), "name='%s'", key);
        const char *p = strstr(scan, needle1);
        if (!p) p = strstr(scan, needle2);
        if (p) {
            const char *val = strstr(p, "\r\n\r\n");
            if (val) val += 4;
            else {
                val = strstr(p, "\n\n");
                if (val) val += 2;
            }
            if (val) {
                const char *end = strstr(val, "\r\n--");
                if (!end) end = strstr(val, "\n--");
                size_t vlen = end ? (size_t)(end - val) : strlen(val);
                if (vlen >= out_size) vlen = out_size - 1;
                memcpy(out, val, vlen);
                out[vlen] = '\0';
                trim_whitespace(out);
                return out[0] != '\0';
            }
        }
        return 0;
    }

    if (get_query_param(scan, key, out, out_size)) {
        trim_whitespace(out);
        return out[0] != '\0';
    }
    return 0;
}

static int body_get_any_str(const char *body, const char * const *keys, size_t key_count, char *out, size_t out_size) {
    out[0] = '\0';
    for (size_t i = 0; i < key_count; i++) {
        if (body_get_str(body, keys[i], out, out_size) && out[0]) {
            return 1;
        }
    }
    return 0;
}

static double json_get_double(const char *json, const char *key, double def_val) {
    char tmp[64];
    if (body_get_str(json, key, tmp, sizeof(tmp)) && tmp[0]) return atof(tmp);
    const char *p = find_json_key(json, key);
    if (!p) return def_val;
    if (*p == '\"') p++;
    return atof(p);
}

static int json_get_int(const char *json, const char *key, int def_val) {
    char tmp[64];
    if (body_get_str(json, key, tmp, sizeof(tmp)) && tmp[0]) return atoi(tmp);
    const char *p = find_json_key(json, key);
    if (!p) return def_val;
    if (*p == '\"') p++;
    return atoi(p);
}

static char *json_get_images_joined(const char *json) {
    StrBuf sb;
    sb_init(&sb, 1024);
    const char *p = find_json_key(json, "images");
    if (!p) {
        const char *q = find_json_key(json, "image");
        if (q && *q == '\"') {
            q++;
            while (*q && *q != '\"') {
                if (*q == '\\' && q[1]) q++;
                sb_append_n(&sb, q, 1); q++;
            }
        }
        return sb.data;
    }
    if (*p == '[') {
        p++;
        int first = 1;
        while (*p && *p != ']') {
            while (*p && (*p == ',' || isspace((unsigned char)*p))) p++;
            if (*p == '\"') {
                p++;
                if (!first) sb_append(&sb, "|||");
                first = 0;
                while (*p && *p != '\"') {
                    if (*p == '\\' && p[1]) {
                        p++;
                        if (*p == '/') sb_append_n(&sb, "/", 1);
                        else sb_append_n(&sb, p, 1);
                        p++;
                    } else sb_append_n(&sb, p, 1), p++;
                }
                if (*p == '\"') p++;
            } else break;
        }
    } else if (*p == '\"') {
        p++;
        while (*p && *p != '\"') {
            if (*p == '\\' && p[1]) p++;
            sb_append_n(&sb, p, 1); p++;
        }
    }
    return sb.data;
}

/* ================= HTTP HELPERS ================= */
static void send_all(SOCKET sock, const char *buf, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        int n = send(sock, buf + sent, (int)(len - sent), 0);
        if (n <= 0) break;
        sent += (size_t)n;
    }
}

static void send_response(SOCKET sock, int code, const char *status_text, const char *content_type, const char *body, size_t body_len, const char *extra_headers) {
    char header[1024];
    int hlen = snprintf(header, sizeof(header),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %zu\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Access-Control-Allow-Methods: GET, POST, PUT, DELETE, OPTIONS\r\n"
        "Access-Control-Allow-Headers: Content-Type\r\n"
        "%s"
        "Connection: close\r\n\r\n",
        code, status_text, content_type, body_len, extra_headers ? extra_headers : "");
    send_all(sock, header, (size_t)hlen);
    if (body && body_len > 0) send_all(sock, body, body_len);
}

static void send_json(SOCKET sock, int code, const char *json_body) {
    const char *st = (code == 200) ? "OK" : (code == 400 ? "Bad Request" : (code == 401 ? "Unauthorized" : (code == 404 ? "Not Found" : "Error")));
    send_response(sock, code, st, "application/json; charset=utf-8", json_body, strlen(json_body), NULL);
}

static void serve_static_file(SOCKET sock, const char *path) {
    const char *fname = (strcmp(path, "/") == 0) ? "index.html" : (path + 1);
    if (strstr(fname, "..")) {
        send_response(sock, 403, "Forbidden", "text/plain", "Forbidden", 9, NULL);
        return;
    }
    FILE *f = fopen(fname, "rb");
    if (!f) {
        send_response(sock, 404, "Not Found", "text/plain", "404 File Not Found", 18, NULL);
        return;
    }
    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = (char *)malloc((size_t)fsize + 1);
    fread(buf, 1, (size_t)fsize, f);
    fclose(f);

    const char *mime = "application/octet-stream";
    if (strstr(fname, ".html")) mime = "text/html; charset=utf-8";
    else if (strstr(fname, ".css")) mime = "text/css; charset=utf-8";
    else if (strstr(fname, ".js")) mime = "application/javascript; charset=utf-8";
    else if (strstr(fname, ".png")) mime = "image/png";
    else if (strstr(fname, ".jpg") || strstr(fname, ".jpeg")) mime = "image/jpeg";
    else if (strstr(fname, ".svg")) mime = "image/svg+xml";

    send_response(sock, 200, "OK", mime, buf, (size_t)fsize, NULL);
    free(buf);
}

/* ================= API HANDLERS ================= */
static void api_register(SOCKET sock, const char *body) {
    static const char * const NAME_KEYS[]  = { "name", "full_name", "fullName", "username", "user_name", "user" };
    static const char * const EMAIL_KEYS[] = { "email", "user_email", "email_address", "mail" };
    static const char * const PHONE_KEYS[] = { "phone", "mobile", "phone_number", "contact" };
    static const char * const PASS_KEYS[]  = { "password", "pass", "pwd", "user_password", "passWord" };
    static const char * const SECQ_KEYS[]  = { "sec_q", "secQuestion", "sec_question", "security_question" };
    static const char * const SECA_KEYS[]  = { "sec_a", "secAnswer", "sec_answer", "security_answer" };

    char name[100], email[100], phone[30], pass[100], sec_q[200], sec_a[100];
    body_get_any_str(body, NAME_KEYS,  sizeof(NAME_KEYS)  / sizeof(NAME_KEYS[0]),  name,  sizeof(name));
    body_get_any_str(body, EMAIL_KEYS, sizeof(EMAIL_KEYS) / sizeof(EMAIL_KEYS[0]), email, sizeof(email));
    body_get_any_str(body, PHONE_KEYS, sizeof(PHONE_KEYS) / sizeof(PHONE_KEYS[0]), phone, sizeof(phone));
    body_get_any_str(body, PASS_KEYS,  sizeof(PASS_KEYS)  / sizeof(PASS_KEYS[0]),  pass,  sizeof(pass));
    body_get_any_str(body, SECQ_KEYS,  sizeof(SECQ_KEYS)  / sizeof(SECQ_KEYS[0]),  sec_q, sizeof(sec_q));
    body_get_any_str(body, SECA_KEYS,  sizeof(SECA_KEYS)  / sizeof(SECA_KEYS[0]),  sec_a, sizeof(sec_a));

    log_msg("[REGISTER] name='%s' email='%s' pass_len=%zu body_len=%zu\n", name, email, strlen(pass), strlen(body));

    if (!name[0] || !email[0] || !pass[0]) {
        send_json(sock, 400, "{\"success\":false,\"message\":\"Name, email and password are required.\"}");
        return;
    }
    if (!sec_q[0]) strcpy(sec_q, "What is your favorite city?");
    if (!sec_a[0]) strcpy(sec_a, "dhaka");

    char pass_hash[64], seca_hash[64];
    hash_secret(pass, pass_hash, sizeof(pass_hash));
    hash_secret(sec_a, seca_hash, sizeof(seca_hash));

    char *en = sql_escape_alloc(name);
    char *ee = sql_escape_alloc(email);
    char *ep = sql_escape_alloc(phone);
    char *eq = sql_escape_alloc(sec_q);

    StrBuf q;
    sb_init(&q, 512);
    sb_appendf(&q,
        "INSERT INTO users (name, email, phone, password, sec_q, sec_a, failed_attempts) "
        "VALUES ('%s','%s','%s','%s','%s','%s',0)", en, ee, ep, pass_hash, eq, seca_hash);

    if (!db_exec(q.data, NULL)) {
        log_msg("[REGISTER DB FAIL] %s\n", g_db_err);
        send_json(sock, 400, "{\"success\":false,\"message\":\"Email already registered or DB error.\"}");
    } else {
        log_activity("REGISTER", email);
        log_msg("[REGISTER OK] Saved '%s' to MySQL & Neon!\n", email);
        send_json(sock, 200, "{\"success\":true,\"message\":\"Registration successful.\"}");
    }
    sb_free(&q);
    free(en); free(ee); free(ep); free(eq);
}

static void api_login(SOCKET sock, const char *body) {
    static const char * const EMAIL_KEYS[] = { "email", "user_email", "username", "email_address", "mail" };
    static const char * const PASS_KEYS[]  = { "password", "pass", "pwd", "user_password", "passWord" };

    char email[100], pass[100];
    body_get_any_str(body, EMAIL_KEYS, sizeof(EMAIL_KEYS) / sizeof(EMAIL_KEYS[0]), email, sizeof(email));
    body_get_any_str(body, PASS_KEYS,  sizeof(PASS_KEYS)  / sizeof(PASS_KEYS[0]),  pass,  sizeof(pass));

    if (strcmp(email, ADMIN_EMAIL) == 0 && strcmp(pass, ADMIN_PASS) == 0) {
        log_activity("ADMIN_LOGIN", email);
        StrBuf res;
        sb_init(&res, 256);
        sb_append(&res, "{\"success\":true,\"role\":\"admin\",\"user\":{\"name\":\"System Admin\",\"email\":");
        sb_append_json_str(&res, ADMIN_EMAIL);
        sb_append(&res, ",\"phone\":\"01700000000\",\"role\":\"admin\"}}");
        send_json(sock, 200, res.data);
        sb_free(&res);
        return;
    }

    char *ee = sql_escape_alloc(email);
    StrBuf q;
    sb_init(&q, 256);
    sb_appendf(&q, "SELECT name, email, phone, password, sec_q, failed_attempts FROM users WHERE email='%s' LIMIT 1", ee);
    free(ee);

    MyResultSet *rs = NULL;
    if (!db_exec(q.data, &rs) || !rs || rs->rows == 0) {
        sb_free(&q);
        if (rs) mysql_rs_free(rs);
        send_json(sock, 401, "{\"success\":false,\"message\":\"Invalid email or password.\"}");
        return;
    }
    sb_free(&q);

    char **row = rs->data[0];
    int failed = atoi(row[5] ? row[5] : "0");
    if (failed >= 5) {
        StrBuf out;
        sb_init(&out, 256);
        sb_append(&out, "{\"success\":false,\"locked\":true,\"message\":\"Account locked after 5 failed attempts. Please reset password.\",\"sec_q\":");
        sb_append_json_str(&out, row[4] ? row[4] : "");
        sb_append(&out, "}");
        mysql_rs_free(rs);
        send_json(sock, 403, out.data);
        sb_free(&out);
        return;
    }

    char pass_hash[64];
    hash_secret(pass, pass_hash, sizeof(pass_hash));
    if (strcmp(pass_hash, row[3]) != 0) {
        failed++;
        char *ee2 = sql_escape_alloc(email);
        char uq[256];
        snprintf(uq, sizeof(uq), "UPDATE users SET failed_attempts=%d WHERE email='%s'", failed, ee2);
        db_exec(uq, NULL);
        free(ee2);

        log_activity("FAILED_LOGIN", email);
        StrBuf out;
        sb_init(&out, 256);
        sb_appendf(&out, "{\"success\":false,\"locked\":%s,\"attempts\":%d,\"message\":\"Invalid password (%d/5 attempts).\",\"sec_q\":",
            failed >= 5 ? "true" : "false", failed, failed);
        sb_append_json_str(&out, row[4] ? row[4] : "");
        sb_append(&out, "}");
        mysql_rs_free(rs);
        send_json(sock, 401, out.data);
        sb_free(&out);
        return;
    }

    char *ee3 = sql_escape_alloc(email);
    char uq[256];
    snprintf(uq, sizeof(uq), "UPDATE users SET failed_attempts=0 WHERE email='%s'", ee3);
    db_exec(uq, NULL);
    free(ee3);

    log_activity("LOGIN", email);
    StrBuf out;
    sb_init(&out, 512);
    sb_append(&out, "{\"success\":true,\"role\":\"customer\",\"user\":{\"name\":");
    sb_append_json_str(&out, row[0]);
    sb_append(&out, ",\"email\":");
    sb_append_json_str(&out, row[1]);
    sb_append(&out, ",\"phone\":");
    sb_append_json_str(&out, row[2]);
    sb_append(&out, ",\"role\":\"customer\"}}");
    mysql_rs_free(rs);
    send_json(sock, 200, out.data);
    sb_free(&out);
}

static void api_reset_password(SOCKET sock, const char *body) {
    static const char * const EMAIL_KEYS[]    = { "email", "user_email", "email_address", "mail" };
    static const char * const SECA_KEYS[]     = { "sec_a", "secAnswer", "sec_answer", "security_answer" };
    static const char * const NEW_PASS_KEYS[] = { "new_password", "newPassword", "password", "pass", "pwd" };

    char email[100], sec_a[100], new_pass[100];
    body_get_any_str(body, EMAIL_KEYS,    sizeof(EMAIL_KEYS)    / sizeof(EMAIL_KEYS[0]),    email,    sizeof(email));
    body_get_any_str(body, SECA_KEYS,     sizeof(SECA_KEYS)     / sizeof(SECA_KEYS[0]),     sec_a,    sizeof(sec_a));
    body_get_any_str(body, NEW_PASS_KEYS, sizeof(NEW_PASS_KEYS) / sizeof(NEW_PASS_KEYS[0]), new_pass, sizeof(new_pass));

    char *ee = sql_escape_alloc(email);
    char q[256];
    snprintf(q, sizeof(q), "SELECT sec_a FROM users WHERE email='%s' LIMIT 1", ee);
    MyResultSet *rs = NULL;
    if (!db_exec(q, &rs) || !rs || rs->rows == 0) {
        if (rs) mysql_rs_free(rs);
        free(ee);
        send_json(sock, 400, "{\"success\":false,\"message\":\"User not found.\"}");
        return;
    }
    char ans_hash[64];
    hash_secret(sec_a, ans_hash, sizeof(ans_hash));
    if (strcmp(rs->data[0][0], ans_hash) != 0) {
        mysql_rs_free(rs);
        free(ee);
        send_json(sock, 400, "{\"success\":false,\"message\":\"Incorrect security answer.\"}");
        return;
    }
    mysql_rs_free(rs);

    char pass_hash[64];
    hash_secret(new_pass, pass_hash, sizeof(pass_hash));
    snprintf(q, sizeof(q), "UPDATE users SET password='%s', failed_attempts=0 WHERE email='%s'", pass_hash, ee);
    db_exec(q, NULL);
    free(ee);

    log_activity("PASSWORD_RESET", email);
    send_json(sock, 200, "{\"success\":true,\"message\":\"Password reset and account unlocked.\"}");
}

static void api_update_profile(SOCKET sock, const char *body) {
    static const char * const EMAIL_KEYS[] = { "email", "user_email", "email_address", "mail" };
    static const char * const NAME_KEYS[]  = { "name", "full_name", "fullName", "username", "user_name" };
    static const char * const PHONE_KEYS[] = { "phone", "mobile", "phone_number", "contact" };
    static const char * const PASS_KEYS[]  = { "password", "new_password", "pass", "pwd" };

    char email[100], name[100], phone[30], new_pass[100];
    body_get_any_str(body, EMAIL_KEYS, sizeof(EMAIL_KEYS) / sizeof(EMAIL_KEYS[0]), email,    sizeof(email));
    body_get_any_str(body, NAME_KEYS,  sizeof(NAME_KEYS)  / sizeof(NAME_KEYS[0]),  name,     sizeof(name));
    body_get_any_str(body, PHONE_KEYS, sizeof(PHONE_KEYS) / sizeof(PHONE_KEYS[0]), phone,    sizeof(phone));
    body_get_any_str(body, PASS_KEYS,  sizeof(PASS_KEYS)  / sizeof(PASS_KEYS[0]),  new_pass, sizeof(new_pass));

    char *ee = sql_escape_alloc(email);
    char *en = sql_escape_alloc(name);
    char *ep = sql_escape_alloc(phone);
    StrBuf q;
    sb_init(&q, 512);
    if (new_pass[0]) {
        char pass_hash[64];
        hash_secret(new_pass, pass_hash, sizeof(pass_hash));
        sb_appendf(&q, "UPDATE users SET name='%s', phone='%s', password='%s' WHERE email='%s'", en, ep, pass_hash, ee);
    } else {
        sb_appendf(&q, "UPDATE users SET name='%s', phone='%s' WHERE email='%s'", en, ep, ee);
    }
    db_exec(q.data, NULL);
    sb_free(&q);
    free(ee); free(en); free(ep);

    log_activity("PROFILE_UPDATE", email);
    send_json(sock, 200, "{\"success\":true,\"message\":\"Profile updated.\"}");
}

static void api_get_vehicles(SOCKET sock) {
    const char *sql =
        "SELECT v.id, v.name, v.type, v.price, v.status, v.seats, v.transmission, v.fuel, "
        "COALESCE(vi.images_joined, ''), "
        "COALESCE((SELECT AVG(r.rating) FROM reviews r WHERE r.vehicle_id = v.id), 0), "
        "COALESCE((SELECT COUNT(*) FROM reviews r WHERE r.vehicle_id = v.id), 0) "
        "FROM vehicles v LEFT JOIN vehicle_images vi ON v.id = vi.vehicle_id "
        "ORDER BY v.id ASC";

    MyResultSet *rs = NULL;
    if (!db_exec(sql, &rs) || !rs) { send_json(sock, 200, "[]"); return; }

    StrBuf out;
    sb_init(&out, 4096);
    sb_append(&out, "[");
    for (int r = 0; r < rs->rows; r++) {
        char **row = rs->data[r];
        if (r > 0) sb_append(&out, ",");
        sb_append(&out, "{\"id\":");           sb_append_json_str(&out, row[0]);
        sb_append(&out, ",\"name\":");         sb_append_json_str(&out, row[1]);
        sb_append(&out, ",\"type\":");         sb_append_json_str(&out, row[2]);
        sb_appendf(&out, ",\"price\":%.2f",    atof(row[3] ? row[3] : "0"));
        sb_append(&out, ",\"status\":");       sb_append_json_str(&out, row[4]);
        sb_append(&out, ",\"seats\":");        sb_append_json_str(&out, row[5]);
        sb_append(&out, ",\"transmission\":"); sb_append_json_str(&out, row[6]);
        sb_append(&out, ",\"fuel\":");         sb_append_json_str(&out, row[7]);
        sb_appendf(&out, ",\"avg_rating\":%.1f,\"review_count\":%d,\"images\":[",
            atof(row[9] ? row[9] : "0"), atoi(row[10] ? row[10] : "0"));

        const char *imgs = row[8] ? row[8] : "";
        if (*imgs) {
            const char *p = imgs;
            int ifirst = 1;
            while (*p) {
                const char *sep = strstr(p, "|||");
                size_t seg_len = sep ? (size_t)(sep - p) : strlen(p);
                if (seg_len > 0) {
                    char *one = (char *)malloc(seg_len + 1);
                    memcpy(one, p, seg_len); one[seg_len] = '\0';
                    if (!ifirst) sb_append(&out, ",");
                    ifirst = 0;
                    sb_append_json_str(&out, one);
                    free(one);
                }
                if (!sep) break;
                p = sep + 3;
            }
        }
        sb_append(&out, "]}");
    }
    sb_append(&out, "]");
    mysql_rs_free(rs);
    send_json(sock, 200, out.data);
    sb_free(&out);
}

static void api_save_vehicle(SOCKET sock, const char *body, int is_update) {
    char id[20], name[100], type[50], status[30], seats[20], trans[20], fuel[20];
    body_get_str(body, "id", id, sizeof(id));
    body_get_str(body, "name", name, sizeof(name));
    body_get_str(body, "type", type, sizeof(type));
    body_get_str(body, "status", status, sizeof(status));
    body_get_str(body, "seats", seats, sizeof(seats));
    body_get_str(body, "transmission", trans, sizeof(trans));
    body_get_str(body, "fuel", fuel, sizeof(fuel));
    double price = json_get_double(body, "price", 0.0);

    if (!id[0] || !name[0]) {
        send_json(sock, 400, "{\"success\":false,\"message\":\"Vehicle ID and Name required.\"}");
        return;
    }
    if (!type[0]) strcpy(type, "Sedan");
    if (!status[0]) strcpy(status, "Available");
    if (!seats[0]) strcpy(seats, "4 Seats");
    if (!trans[0]) strcpy(trans, "Auto");
    if (!fuel[0]) strcpy(fuel, "Octane");

    char *eid = sql_escape_alloc(id);
    char *en = sql_escape_alloc(name);
    char *et = sql_escape_alloc(type);
    char *es = sql_escape_alloc(status);
    char *est = sql_escape_alloc(seats);
    char *etr = sql_escape_alloc(trans);
    char *ef = sql_escape_alloc(fuel);

    StrBuf q;
    sb_init(&q, 512);
    if (is_update) {
        sb_appendf(&q,
            "UPDATE vehicles SET name='%s', type='%s', price=%.2f, status='%s', seats='%s', transmission='%s', fuel='%s' WHERE id='%s'",
            en, et, price, es, est, etr, ef, eid);
    } else {
        sb_appendf(&q,
            "INSERT INTO vehicles (id, name, type, price, status, seats, transmission, fuel) "
            "VALUES ('%s','%s','%s',%.2f,'%s','%s','%s','%s')", eid, en, et, price, es, est, etr, ef);
    }

    if (!db_exec(q.data, NULL)) {
        sb_free(&q);
        free(eid); free(en); free(et); free(es); free(est); free(etr); free(ef);
        send_json(sock, 400, "{\"success\":false,\"message\":\"Vehicle ID already exists or DB error.\"}");
        return;
    }
    sb_free(&q);

    if (strstr(body, "\"images\"") || strstr(body, "\"image\"")) {
        char *imgs_joined = json_get_images_joined(body);
        char *eimg = sql_escape_alloc(imgs_joined);
        StrBuf iq;
        sb_init(&iq, strlen(eimg) + 128);
        sb_appendf(&iq,
            "INSERT INTO vehicle_images (vehicle_id, images_joined) VALUES ('%s','%s') "
            "ON DUPLICATE KEY UPDATE images_joined='%s'", eid, eimg, eimg);
        db_exec(iq.data, NULL);
        sb_free(&iq);
        free(eimg);
        free(imgs_joined);
    }

    log_activity(is_update ? "VEHICLE_UPDATE" : "VEHICLE_ADD", id);
    free(eid); free(en); free(et); free(es); free(est); free(etr); free(ef);
    send_json(sock, 200, "{\"success\":true,\"message\":\"Vehicle saved.\"}");
}

static void api_vehicle_status(SOCKET sock, const char *body) {
    char id[20], status[30];
    body_get_str(body, "id", id, sizeof(id));
    body_get_str(body, "status", status, sizeof(status));
    char *eid = sql_escape_alloc(id);
    char *es = sql_escape_alloc(status);
    char q[256];
    snprintf(q, sizeof(q), "UPDATE vehicles SET status='%s' WHERE id='%s'", es, eid);
    db_exec(q, NULL);
    log_activity("VEHICLE_STATUS", id);
    free(eid); free(es);
    send_json(sock, 200, "{\"success\":true}");
}

static void api_vehicle_delete(SOCKET sock, const char *body) {
    char id[20];
    body_get_str(body, "id", id, sizeof(id));
    char *eid = sql_escape_alloc(id);
    char q[256];
    snprintf(q, sizeof(q), "DELETE FROM vehicle_images WHERE vehicle_id='%s'", eid);
    db_exec(q, NULL);
    snprintf(q, sizeof(q), "DELETE FROM vehicles WHERE id='%s'", eid);
    db_exec(q, NULL);
    log_activity("VEHICLE_DELETE", id);
    free(eid);
    send_json(sock, 200, "{\"success\":true}");
}

static void api_book_rental(SOCKET sock, const char *body) {
    char email[100], vid[20], sdate[30], edate[30], pay[30], driver[30], pickup[60], promo[30];
    body_get_str(body, "user_email", email, sizeof(email));
    if (!email[0]) body_get_str(body, "email", email, sizeof(email));
    body_get_str(body, "vehicle_id", vid, sizeof(vid));
    body_get_str(body, "start_date", sdate, sizeof(sdate));
    body_get_str(body, "end_date", edate, sizeof(edate));
    body_get_str(body, "payment_method", pay, sizeof(pay));
    body_get_str(body, "driver_mode", driver, sizeof(driver));
    body_get_str(body, "pickup_loc", pickup, sizeof(pickup));
    body_get_str(body, "promo_code", promo, sizeof(promo));

    if (!driver[0]) strcpy(driver, "Self-Drive");
    if (!pickup[0]) strcpy(pickup, "Ashulia");
    if (!promo[0])  strcpy(promo, "None");
    if (!pay[0])    strcpy(pay, "bKash");

    int d1 = parse_date_days(sdate);
    int d2 = parse_date_days(edate);
    if (d1 < 0 || d2 < 0 || d2 < d1) {
        send_json(sock, 400, "{\"success\":false,\"message\":\"Invalid booking dates.\"}");
        return;
    }
    int days = (d2 - d1) + 1;

    char *evid = sql_escape_alloc(vid);
    char q[512];
    snprintf(q, sizeof(q), "SELECT name, price, status FROM vehicles WHERE id='%s' LIMIT 1", evid);
    MyResultSet *vrs = NULL;
    if (!db_exec(q, &vrs) || !vrs || vrs->rows == 0) {
        if (vrs) mysql_rs_free(vrs);
        free(evid);
        send_json(sock, 404, "{\"success\":false,\"message\":\"Vehicle not found.\"}");
        return;
    }
    if (strcmp(vrs->data[0][2], "Under Maintenance") == 0) {
        mysql_rs_free(vrs);
        free(evid);
        send_json(sock, 400, "{\"success\":false,\"message\":\"Vehicle is under maintenance.\"}");
        return;
    }
    char vname[100];
    strncpy(vname, vrs->data[0][0], sizeof(vname) - 1); vname[sizeof(vname) - 1] = '\0';
    double daily_price = atof(vrs->data[0][1]);
    mysql_rs_free(vrs);

    snprintf(q, sizeof(q), "SELECT start_date, end_date FROM rentals WHERE vehicle_id='%s' AND status='Active'", evid);
    MyResultSet *ors = NULL;
    if (db_exec(q, &ors) && ors) {
        int overlap = 0;
        for (int r = 0; r < ors->rows; r++) {
            int od1 = parse_date_days(ors->data[r][0]);
            int od2 = parse_date_days(ors->data[r][1]);
            if (d1 <= od2 && d2 >= od1) { overlap = 1; break; }
        }
        mysql_rs_free(ors);
        if (overlap) {
            free(evid);
            send_json(sock, 400, "{\"success\":false,\"message\":\"Vehicle is already booked for selected dates.\"}");
            return;
        }
    }

    double total = daily_price * days;
    if (_stricmp(driver, "With Driver") == 0) total += 800.0 * days;
    if (_stricmp(promo, "CHAKA10") == 0) total *= 0.90;
    else if (_stricmp(promo, "FIRST500") == 0) { total -= 500.0; if (total < 0) total = 0; }

    char rid[32];
    snprintf(rid, sizeof(rid), "RNT-%ld", (long)time(NULL) % 1000000);

    char *ee = sql_escape_alloc(email);
    char *evn = sql_escape_alloc(vname);
    char *esd = sql_escape_alloc(sdate);
    char *eed = sql_escape_alloc(edate);
    char *epay = sql_escape_alloc(pay);
    char *edrv = sql_escape_alloc(driver);
    char *epick = sql_escape_alloc(pickup);
    char *epro = sql_escape_alloc(promo);

    StrBuf iq;
    sb_init(&iq, 512);
    sb_appendf(&iq,
        "INSERT INTO rentals (rental_id, user_email, vehicle_id, vehicle_name, start_date, end_date, total_cost, payment_method, status, driver_mode, pickup_loc, promo_code) "
        "VALUES ('%s','%s','%s','%s','%s','%s',%.2f,'%s','Active','%s','%s','%s')",
        rid, ee, evid, evn, esd, eed, total, epay, edrv, epick, epro);
    db_exec(iq.data, NULL);
    sb_free(&iq);

    snprintf(q, sizeof(q), "UPDATE vehicles SET status='Rented' WHERE id='%s'", evid);
    db_exec(q, NULL);

    char lmsg[160];
    snprintf(lmsg, sizeof(lmsg), "%s booked %s (%s)", email, vid, rid);
    log_activity("BOOKING", lmsg);

    free(evid); free(ee); free(evn); free(esd); free(eed); free(epay); free(edrv); free(epick); free(epro);

    StrBuf out;
    sb_init(&out, 256);
    sb_appendf(&out, "{\"success\":true,\"rental_id\":\"%s\",\"total_cost\":%.2f,\"message\":\"Booking confirmed!\"}", rid, total);
    send_json(sock, 200, out.data);
    sb_free(&out);
}

static void api_get_rentals(SOCKET sock, const char *query_str) {
    char email[100];
    StrBuf q;
    sb_init(&q, 256);
    if (get_query_param(query_str, "email", email, sizeof(email)) && email[0]) {
        char *ee = sql_escape_alloc(email);
        sb_appendf(&q,
            "SELECT rental_id, user_email, vehicle_id, vehicle_name, start_date, end_date, total_cost, "
            "payment_method, status, driver_mode, pickup_loc, promo_code FROM rentals WHERE user_email='%s' ORDER BY rental_id DESC", ee);
        free(ee);
    } else {
        sb_append(&q,
            "SELECT rental_id, user_email, vehicle_id, vehicle_name, start_date, end_date, total_cost, "
            "payment_method, status, driver_mode, pickup_loc, promo_code FROM rentals ORDER BY rental_id DESC");
    }

    MyResultSet *rs = NULL;
    if (!db_exec(q.data, &rs) || !rs) { sb_free(&q); send_json(sock, 200, "[]"); return; }
    sb_free(&q);

    StrBuf out;
    sb_init(&out, 2048);
    sb_append(&out, "[");
    for (int r = 0; r < rs->rows; r++) {
        char **row = rs->data[r];
        if (r > 0) sb_append(&out, ",");
        sb_append(&out, "{\"rental_id\":");      sb_append_json_str(&out, row[0]);
        sb_append(&out, ",\"user_email\":");     sb_append_json_str(&out, row[1]);
        sb_append(&out, ",\"vehicle_id\":");     sb_append_json_str(&out, row[2]);
        sb_append(&out, ",\"vehicle_name\":");   sb_append_json_str(&out, row[3]);
        sb_append(&out, ",\"start_date\":");     sb_append_json_str(&out, row[4]);
        sb_append(&out, ",\"end_date\":");       sb_append_json_str(&out, row[5]);
        sb_appendf(&out, ",\"total_cost\":%.2f",  atof(row[6] ? row[6] : "0"));
        sb_append(&out, ",\"payment_method\":"); sb_append_json_str(&out, row[7]);
        sb_append(&out, ",\"status\":");         sb_append_json_str(&out, row[8]);
        sb_append(&out, ",\"driver_mode\":");    sb_append_json_str(&out, row[9]);
        sb_append(&out, ",\"pickup_loc\":");     sb_append_json_str(&out, row[10]);
        sb_append(&out, ",\"promo_code\":");     sb_append_json_str(&out, row[11]);
        sb_append(&out, "}");
    }
    sb_append(&out, "]");
    mysql_rs_free(rs);
    send_json(sock, 200, out.data);
    sb_free(&out);
}

static void api_extend_rental(SOCKET sock, const char *body) {
    char rid[30], new_end[30];
    body_get_str(body, "rental_id", rid, sizeof(rid));
    body_get_str(body, "new_end_date", new_end, sizeof(new_end));

    char *erid = sql_escape_alloc(rid);
    char q[512];
    snprintf(q, sizeof(q),
        "SELECT r.end_date, r.total_cost, r.driver_mode, v.price "
        "FROM rentals r JOIN vehicles v ON r.vehicle_id = v.id WHERE r.rental_id='%s' AND r.status='Active'", erid);
    MyResultSet *rs = NULL;
    if (!db_exec(q, &rs) || !rs || rs->rows == 0) {
        if (rs) mysql_rs_free(rs);
        free(erid);
        send_json(sock, 404, "{\"success\":false,\"message\":\"Active rental not found.\"}");
        return;
    }

    int old_d = parse_date_days(rs->data[0][0]);
    int new_d = parse_date_days(new_end);
    if (new_d <= old_d) {
        mysql_rs_free(rs);
        free(erid);
        send_json(sock, 400, "{\"success\":false,\"message\":\"New end date must be after current end date.\"}");
        return;
    }
    int extra_days = new_d - old_d;
    double extra_cost = extra_days * atof(rs->data[0][3]);
    if (_stricmp(rs->data[0][2], "With Driver") == 0) extra_cost += 800.0 * extra_days;
    double updated_total = atof(rs->data[0][1]) + extra_cost;
    mysql_rs_free(rs);

    char *ened = sql_escape_alloc(new_end);
    snprintf(q, sizeof(q), "UPDATE rentals SET end_date='%s', total_cost=%.2f WHERE rental_id='%s'", ened, updated_total, erid);
    db_exec(q, NULL);
    log_activity("RENTAL_EXTEND", rid);
    free(ened); free(erid);

    StrBuf out;
    sb_init(&out, 128);
    sb_appendf(&out, "{\"success\":true,\"total_cost\":%.2f,\"extra_cost\":%.2f}", updated_total, extra_cost);
    send_json(sock, 200, out.data);
    sb_free(&out);
}

static void api_finish_rental(SOCKET sock, const char *body, const char *new_status) {
    char rid[30], note[128];
    body_get_str(body, "rental_id", rid, sizeof(rid));
    body_get_str(body, "note", note, sizeof(note));

    char *erid = sql_escape_alloc(rid);
    char q[256];
    snprintf(q, sizeof(q), "SELECT vehicle_id FROM rentals WHERE rental_id='%s' LIMIT 1", erid);
    MyResultSet *rs = NULL;
    if (db_exec(q, &rs) && rs && rs->rows > 0) {
        char *evid = sql_escape_alloc(rs->data[0][0]);
        snprintf(q, sizeof(q), "UPDATE vehicles SET status='Available' WHERE id='%s'", evid);
        db_exec(q, NULL);
        free(evid);
    }
    if (rs) mysql_rs_free(rs);

    snprintf(q, sizeof(q), "UPDATE rentals SET status='%s' WHERE rental_id='%s'", new_status, erid);
    db_exec(q, NULL);
    free(erid);

    char lmsg[200];
    snprintf(lmsg, sizeof(lmsg), "%s -> %s %s", rid, new_status, note[0] ? note : "");
    log_activity(strcmp(new_status, "Returned") == 0 ? "RENTAL_RETURN" : "RENTAL_CANCEL", lmsg);
    send_json(sock, 200, "{\"success\":true}");
}

static void api_get_reviews(SOCKET sock, const char *query_str) {
    char vid[20];
    StrBuf q;
    sb_init(&q, 256);
    if (get_query_param(query_str, "vehicle_id", vid, sizeof(vid)) && vid[0]) {
        char *evid = sql_escape_alloc(vid);
        sb_appendf(&q, "SELECT rental_id, vehicle_id, user_email, rating, comment FROM reviews WHERE vehicle_id='%s' ORDER BY id DESC", evid);
        free(evid);
    } else {
        sb_append(&q, "SELECT rental_id, vehicle_id, user_email, rating, comment FROM reviews ORDER BY id DESC");
    }

    MyResultSet *rs = NULL;
    if (!db_exec(q.data, &rs) || !rs) { sb_free(&q); send_json(sock, 200, "[]"); return; }
    sb_free(&q);

    StrBuf out;
    sb_init(&out, 1024);
    sb_append(&out, "[");
    for (int r = 0; r < rs->rows; r++) {
        char **row = rs->data[r];
        if (r > 0) sb_append(&out, ",");
        sb_append(&out, "{\"rental_id\":");   sb_append_json_str(&out, row[0]);
        sb_append(&out, ",\"vehicle_id\":");  sb_append_json_str(&out, row[1]);
        sb_append(&out, ",\"user_email\":");  sb_append_json_str(&out, row[2]);
        sb_appendf(&out, ",\"rating\":%d",    atoi(row[3] ? row[3] : "5"));
        sb_append(&out, ",\"comment\":");     sb_append_json_str(&out, row[4]);
        sb_append(&out, "}");
    }
    sb_append(&out, "]");
    mysql_rs_free(rs);
    send_json(sock, 200, out.data);
    sb_free(&out);
}

static void api_post_review(SOCKET sock, const char *body) {
    char rid[30], vid[20], email[100], comment[512];
    body_get_str(body, "rental_id", rid, sizeof(rid));
    body_get_str(body, "vehicle_id", vid, sizeof(vid));
    body_get_str(body, "user_email", email, sizeof(email));
    body_get_str(body, "comment", comment, sizeof(comment));
    int rating = json_get_int(body, "rating", 5);
    if (rating < 1) rating = 1;
    if (rating > 5) rating = 5;

    char *erid = sql_escape_alloc(rid);
    char *evid = sql_escape_alloc(vid);
    char *ee = sql_escape_alloc(email);
    char *ec = sql_escape_alloc(comment);

    StrBuf q;
    sb_init(&q, 512);
    sb_appendf(&q, "INSERT INTO reviews (rental_id, vehicle_id, user_email, rating, comment) VALUES ('%s','%s','%s',%d,'%s')",
        erid, evid, ee, rating, ec);

    if (!db_exec(q.data, NULL)) {
        send_json(sock, 400, "{\"success\":false,\"message\":\"You already reviewed this trip.\"}");
    } else {
        log_activity("REVIEW", rid);
        send_json(sock, 200, "{\"success\":true,\"message\":\"Thank you for your review!\"}");
    }
    sb_free(&q);
    free(erid); free(evid); free(ee); free(ec);
}

static void api_get_users(SOCKET sock) {
    MyResultSet *rs = NULL;
    if (!db_exec("SELECT name, email, phone, failed_attempts FROM users ORDER BY id DESC", &rs) || !rs) {
        send_json(sock, 200, "[]");
        return;
    }
    StrBuf out;
    sb_init(&out, 1024);
    sb_append(&out, "[");
    for (int r = 0; r < rs->rows; r++) {
        char **row = rs->data[r];
        if (r > 0) sb_append(&out, ",");
        sb_append(&out, "{\"name\":");  sb_append_json_str(&out, row[0]);
        sb_append(&out, ",\"email\":"); sb_append_json_str(&out, row[1]);
        sb_append(&out, ",\"phone\":"); sb_append_json_str(&out, row[2]);
        sb_appendf(&out, ",\"locked\":%s}", atoi(row[3] ? row[3] : "0") >= 5 ? "true" : "false");
    }
    sb_append(&out, "]");
    mysql_rs_free(rs);
    send_json(sock, 200, out.data);
    sb_free(&out);
}

static void api_get_logs(SOCKET sock) {
    MyResultSet *rs = NULL;
    if (!db_exec("SELECT created_at, action, details FROM activity_log ORDER BY id DESC LIMIT 50", &rs) || !rs) {
        send_json(sock, 200, "[]");
        return;
    }
    StrBuf out;
    sb_init(&out, 2048);
    sb_append(&out, "[");
    for (int r = 0; r < rs->rows; r++) {
        char **row = rs->data[r];
        if (r > 0) sb_append(&out, ",");
        sb_append(&out, "{\"timestamp\":"); sb_append_json_str(&out, row[0]);
        sb_append(&out, ",\"action\":");    sb_append_json_str(&out, row[1]);
        sb_append(&out, ",\"details\":");   sb_append_json_str(&out, row[2]);
        sb_append(&out, "}");
    }
    sb_append(&out, "]");
    mysql_rs_free(rs);
    send_json(sock, 200, out.data);
    sb_free(&out);
}

static void api_get_analytics(SOCKET sock) {
    double total_rev = 0, bkash = 0, nagad = 0, card = 0, cod = 0;
    int active_rentals = 0, total_fleet = 0, driver_trips = 0, promo_trips = 0;

    MyResultSet *frs = NULL;
    if (db_exec("SELECT COUNT(*) FROM vehicles", &frs) && frs) {
        if (frs->rows > 0) total_fleet = atoi(frs->data[0][0]);
        mysql_rs_free(frs);
    }

    MyResultSet *rrs = NULL;
    if (db_exec("SELECT total_cost, payment_method, status, driver_mode, promo_code FROM rentals", &rrs) && rrs) {
        for (int r = 0; r < rrs->rows; r++) {
            char **row = rrs->data[r];
            double c = atof(row[0] ? row[0] : "0");
            const char *pm = row[1] ? row[1] : "";
            const char *st = row[2] ? row[2] : "";
            const char *dm = row[3] ? row[3] : "";
            const char *pr = row[4] ? row[4] : "None";
            if (strcmp(st, "Cancelled") != 0) {
                total_rev += c;
                if (_stricmp(pm, "bKash") == 0) bkash += c;
                else if (_stricmp(pm, "Nagad") == 0) nagad += c;
                else if (strstr(pm, "Card")) card += c;
                else cod += c;
            }
            if (strcmp(st, "Active") == 0) active_rentals++;
            if (_stricmp(dm, "With Driver") == 0) driver_trips++;
            if (_stricmp(pr, "None") != 0 && pr[0] != '\0') promo_trips++;
        }
        mysql_rs_free(rrs);
    }

    StrBuf out;
    sb_init(&out, 512);
    sb_appendf(&out,
        "{\"total_revenue\":%.2f,\"active_rentals\":%d,\"total_fleet\":%d,"
        "\"driver_trips\":%d,\"promo_trips\":%d,"
        "\"gateways\":{\"bKash\":%.2f,\"Nagad\":%.2f,\"Credit Card\":%.2f,\"Cash on Delivery\":%.2f}}",
        total_rev, active_rentals, total_fleet, driver_trips, promo_trips, bkash, nagad, card, cod);
    send_json(sock, 200, out.data);
    sb_free(&out);
}

static void api_export_csv(SOCKET sock) {
    StrBuf csv;
    sb_init(&csv, 2048);
    sb_append(&csv, "Rental ID,Customer Email,Vehicle ID,Vehicle Name,Start Date,End Date,Total Cost,Payment Method,Status,Driver Mode,Pickup Location,Promo Code\n");
    MyResultSet *rs = NULL;
    if (db_exec("SELECT rental_id,user_email,vehicle_id,vehicle_name,start_date,end_date,total_cost,payment_method,status,driver_mode,pickup_loc,promo_code FROM rentals ORDER BY rental_id DESC", &rs) && rs) {
        for (int r = 0; r < rs->rows; r++) {
            char **row = rs->data[r];
            sb_appendf(&csv, "%s,%s,%s,\"%s\",%s,%s,%s,%s,%s,%s,%s,%s\n",
                row[0], row[1], row[2], row[3], row[4], row[5], row[6], row[7], row[8], row[9], row[10], row[11]);
        }
        mysql_rs_free(rs);
    }
    send_response(sock, 200, "OK", "text/csv; charset=utf-8", csv.data, csv.len,
        "Content-Disposition: attachment; filename=\"rentals_report.csv\"\r\n");
    sb_free(&csv);
}

/* ================= REQUEST ROUTER ================= */
static void handle_client(SOCKET client) {
    char *req = (char *)malloc(65536);
    size_t cap = 65536, total = 0;
    size_t header_end = 0, content_len = 0;

    while (total < MAX_REQ_SIZE) {
        if (total + 4096 > cap) {
            cap *= 2;
            if (cap > MAX_REQ_SIZE) cap = MAX_REQ_SIZE;
            req = (char *)realloc(req, cap);
        }
        int n = recv(client, req + total, (int)(cap - total - 1), 0);
        if (n <= 0) break;
        total += (size_t)n;
        req[total] = '\0';

        if (!header_end) {
            char *p = strstr(req, "\r\n\r\n");
            if (p) {
                header_end = (size_t)(p - req) + 4;
                char *cl = strstr(req, "Content-Length:");
                if (!cl) cl = strstr(req, "content-length:");
                if (cl) content_len = (size_t)atoll(cl + 15);
            }
        }
        if (header_end && total >= header_end + content_len) break;
    }

    if (total == 0) { free(req); return; }

    char method[16] = {0}, full_path[512] = {0};
    sscanf(req, "%15s %511s", method, full_path);

    if (strcmp(method, "OPTIONS") == 0) {
        send_response(client, 200, "OK", "text/plain", "", 0, NULL);
        free(req);
        return;
    }

    char path[512] = {0}, query[512] = {0};
    char *qmark = strchr(full_path, '?');
    if (qmark) {
        size_t plen = (size_t)(qmark - full_path);
        memcpy(path, full_path, plen); path[plen] = '\0';
        strncpy(query, qmark + 1, sizeof(query) - 1);
    } else {
        strncpy(path, full_path, sizeof(path) - 1);
    }

    size_t raw_body_len = (header_end && total > header_end) ? (total - header_end) : 0;
    char *body = normalize_http_body(req, header_end ? (req + header_end) : "", raw_body_len);

    if (strncmp(path, "/api/", 5) == 0) {
        log_msg("[API] %s %s (body=%zu bytes)\n", method, path, strlen(body));
        if (strcmp(path, "/api/register") == 0 && strcmp(method, "POST") == 0) api_register(client, body);
        else if (strcmp(path, "/api/login") == 0 && strcmp(method, "POST") == 0) api_login(client, body);
        else if (strcmp(path, "/api/reset-password") == 0 && strcmp(method, "POST") == 0) api_reset_password(client, body);
        else if (strcmp(path, "/api/profile") == 0 && strcmp(method, "POST") == 0) api_update_profile(client, body);
        else if (strcmp(path, "/api/vehicles") == 0 && strcmp(method, "GET") == 0) api_get_vehicles(client);
        else if (strcmp(path, "/api/vehicles") == 0 && strcmp(method, "POST") == 0) api_save_vehicle(client, body, 0);
        else if ((strcmp(path, "/api/vehicles/update") == 0 || (strcmp(path, "/api/vehicles") == 0 && strcmp(method, "PUT") == 0))) api_save_vehicle(client, body, 1);
        else if (strcmp(path, "/api/vehicles/status") == 0) api_vehicle_status(client, body);
        else if (strcmp(path, "/api/vehicles/delete") == 0 || (strcmp(path, "/api/vehicles") == 0 && strcmp(method, "DELETE") == 0)) api_vehicle_delete(client, body);
        else if ((strcmp(path, "/api/book") == 0 || strcmp(path, "/api/rentals") == 0) && strcmp(method, "POST") == 0) api_book_rental(client, body);
        else if (strcmp(path, "/api/rentals") == 0 && strcmp(method, "GET") == 0) api_get_rentals(client, query);
        else if (strcmp(path, "/api/rentals/extend") == 0) api_extend_rental(client, body);
        else if (strcmp(path, "/api/rentals/return") == 0) api_finish_rental(client, body, "Returned");
        else if (strcmp(path, "/api/rentals/cancel") == 0) api_finish_rental(client, body, "Cancelled");
        else if (strcmp(path, "/api/reviews") == 0 && strcmp(method, "GET") == 0) api_get_reviews(client, query);
        else if (strcmp(path, "/api/reviews") == 0 && strcmp(method, "POST") == 0) api_post_review(client, body);
        else if (strcmp(path, "/api/users") == 0) api_get_users(client);
        else if (strcmp(path, "/api/logs") == 0) api_get_logs(client);
        else if (strcmp(path, "/api/analytics") == 0) api_get_analytics(client);
        else if (strcmp(path, "/api/export-csv") == 0) api_export_csv(client);
        else send_json(client, 404, "{\"success\":false,\"message\":\"API route not found.\"}");
    } else {
        serve_static_file(client, path);
    }

    free(body);
    free(req);
}

/* ================= MAIN ================= */
int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

    load_config();
    log_msg("Starting ChakaGo Server (MySQL + Neon Dual Sync)...\n");

    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        log_msg("[ERROR] WSAStartup failed.\n");
        return 1;
    }

    if (!db_init()) {
        log_msg("[STOP] Please start MySQL in XAMPP Control Panel and try again.\n");
        WSACleanup();
        return 1;
    }

    SOCKET srv = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof(opt));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons((unsigned short)SERVER_PORT);

    if (bind(srv, (struct sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR) {
        log_msg("[ERROR] Bind failed on port %d. Port may be in use.\n", SERVER_PORT);
        closesocket(srv);
        db_close_sock();
        WSACleanup();
        return 1;
    }

    listen(srv, 32);
    log_msg("====================================================\n");
    log_msg(" ChakaGo C + XAMPP MySQL + Neon Server Running!\n");
    log_msg(" Open Browser: http://localhost:%d\n", SERVER_PORT);
    log_msg(" MySQL DB    : http://localhost/phpmyadmin -> %s\n", DB_NAME);
    log_msg(" Neon Cloud  : ep-divine-star-be0orkwk-pooler.c-9.us-east-2.aws.neon.tech\n");
    log_msg("====================================================\n");

    while (1) {
        SOCKET client = accept(srv, NULL, NULL);
        if (client != INVALID_SOCKET) {
            handle_client(client);
            closesocket(client);
        }
    }

    closesocket(srv);
    db_close_sock();
    WSACleanup();
    return 0;
}
