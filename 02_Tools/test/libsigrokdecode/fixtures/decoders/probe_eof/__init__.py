'''
Test probe: annotates EOF handling and flush() order, and raises from a
chosen method (metadata, flush or reset) once to check the engine clears it.
'''

from .pd import Decoder
