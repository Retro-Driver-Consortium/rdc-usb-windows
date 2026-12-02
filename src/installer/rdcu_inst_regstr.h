#ifndef RDCU_INST_REGSTR_H
#define RDCU_INST_REGSTR_H

/* A registry string can omit its NUL. Append one only if it fits. */
static int inst_reg_terminate(char *text, unsigned long bytes,
                              unsigned long cap)
{
    if (bytes < cap) {
        text[bytes] = '\0';
        return 1;
    }
    return cap != 0 && bytes == cap && text[bytes - 1] == '\0';
}

#endif
