/* Inspect the current persistence layout without enabling additional ports. */
#include <assert.h>
#include <stdio.h>
#include "../src/starter/config.c"

struct candidate_four_port_record {
    uint32_t schema, generation;
    struct node_config config;
    uint8_t ports[2 + 4 * ODN_PORT_CONFIG_WIRE_SIZE];
    uint8_t reserved[2];
    uint8_t scenes[4][512];
    struct odn_security_config security;
    uint32_t crc;
    uint16_t commit;
};

int main(void)
{
    assert(STARTER_PORT_COUNT == 2);
    assert(sizeof(struct config_record_v4) <= ODN_FLASH_PAGE);
    /* Two additional ports each need a scene and one encoded port record. */
    assert(sizeof(struct candidate_four_port_record) ==
           sizeof(struct config_record_v4) + 2 * (512 + ODN_PORT_CONFIG_WIRE_SIZE));
    assert(sizeof(struct candidate_four_port_record) > ODN_FLASH_PAGE);
    size_t pages_per_bank = (sizeof(struct candidate_four_port_record) + ODN_FLASH_PAGE - 1) / ODN_FLASH_PAGE;
    assert(pages_per_bank == 2);
    printf("Configuration capacity: two ports=%zu bytes, hypothetical four=%zu bytes, %zu pages per bank\n",
           sizeof(struct config_record_v4), sizeof(struct candidate_four_port_record), pages_per_bank);
}
