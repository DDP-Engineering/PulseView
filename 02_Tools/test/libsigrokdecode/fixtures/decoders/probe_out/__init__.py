'''
Test probe: registers outputs of every type, emits well-formed and malformed
put() data on the first rising edge of channel d, and annotates register()
results, module constants, worker threading and flush() calls.
'''

from .pd import Decoder
