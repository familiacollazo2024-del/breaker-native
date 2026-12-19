#include <assert.h>
#include "bn_input.h"

int main(void)
{
    BN_Input input;
    bn_input_init(&input);
    assert(bn_input_take_any(&input) == -1);
    bn_input_key_event(&input, BN_KEY_A);
    bn_input_key_event(&input, BN_KEY_B);
    assert(bn_input_take_any(&input) == BN_KEY_A);
    assert(bn_input_take_any(&input) == BN_KEY_B);
    assert(bn_input_take_any(&input) == -1);
    bn_input_key_event(&input, (uint8_t)(BN_KEY_A | 0x80u));
    bn_input_key_event(&input, BN_KEY_A);
    assert(bn_input_take_any(&input) == BN_KEY_A);
    return 0;
}
