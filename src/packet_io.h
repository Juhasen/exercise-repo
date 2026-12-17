/*
 * packet_io.h - packet capture files in text form
 */
#ifndef FWPE_PACKET_IO_H
#define FWPE_PACKET_IO_H

#include "fwtypes.h"

#include <string>

struct PacketList {
    Packet* items;
    int     count;
    int     capacity;
    int     badLines;
};

void        packet_list_init(PacketList* l);
void        packet_list_free(PacketList* l);
int         packet_list_push(PacketList* l, const Packet* p);
int         packets_load(const char* path, PacketList* out);
int         packet_parse_line(const char* line, Packet* out);
std::string format_packet(const Packet* p);
int         packet_make(Packet* out, int proto, const char* src, int sport,
                        const char* dst, int dport, ulong_t bytes);

#endif /* FWPE_PACKET_IO_H */
