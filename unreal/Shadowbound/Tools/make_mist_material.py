# Creates the two materials of ASDMist, both drawn on many spheres (instances) that are soft all round and have no edge
# where they meet the floor or a body:
# - /Game/SD/Materials/M_Mist: dust, steam or poison (Colour). It covers what is behind it.
# - /Game/SD/Materials/M_Ember: light that is added (Colour): sparks and embers.
# Each instance's own number (custom data 0): how thick, or how bright, it is.
#   Tools of the handoff: mat.sh make_mist_material.py
import os
import sys

import unreal

sys.path.append(os.path.dirname(__file__))
from sd_material import OUT, add, custom, fresh, pick, save

P = unreal.MaterialProperty


def wires(m, colour):
    X = unreal
    return {'N': add(m, X.MaterialExpressionVertexNormalWS, -900, 0), 'V': add(m, X.MaterialExpressionCameraVectorWS, -900, 100),
            'P': add(m, X.MaterialExpressionWorldPosition, -900, 200), 'T': add(m, X.MaterialExpressionTime, -900, 300),
            'I': add(m, X.MaterialExpressionPerInstanceCustomData, -900, 400, data_index=0, const_default_value=1.0),
            'E': add(m, X.MaterialExpressionEyeAdaptation, -900, 500),
            'C': add(m, X.MaterialExpressionVectorParameter, -900, 600, parameter_name='Colour', default_value=colour),
            'Z': add(m, X.MaterialExpressionSceneDepth, -900, 800), 'Q': add(m, X.MaterialExpressionPixelDepth, -900, 900)}


# (torn: in big soft rags that drift up)
TORN = '''
float3 q = P * 0.052 + float3(T * 0.2, 0.0, -T * 0.5);
float torn = 0.5 + 0.5 * sin(q.x * 1.7 + 1.9 * sin(q.z * 1.3 + q.y * 0.9) + q.z);
torn *= 0.6 + 0.4 * sin(q.x * 3.7 - q.z * 2.3 + 1.6 * sin(q.z * 2.1 + q.x * 1.1));
'''

M = fresh('M_Mist', unreal.BlendMode.BLEND_TRANSLUCENT)
w = wires(M, unreal.LinearColor(0.2, 0.18, 0.15, 1.0))
custom(M, -500, -200, TORN + 'return C.rgb * (0.55 + 0.8 * torn) / max(E, 1.0e-6);', pick(w, 'PTCE'), OUT.CMOT_FLOAT3, P.MP_EMISSIVE_COLOR)
custom(M, -500, 100, TORN + '''
float round = saturate(dot(normalize(N), normalize(V)));
return saturate(I * round * round * (0.35 + 0.85 * torn)) * saturate((Z - Q) / 45.0);
''', pick(w, 'NVPTIZQ'), OUT.CMOT_FLOAT1, P.MP_OPACITY)
save(M)

M = fresh('M_Ember', unreal.BlendMode.BLEND_ADDITIVE)
w = wires(M, unreal.LinearColor(1.0, 0.25, 0.04, 1.0))
custom(M, -500, 0, '''
float round = saturate(dot(normalize(N), normalize(V)));
return C.rgb * I * round * round * round / max(E, 1.0e-6);
''', pick(w, 'NVICE'), OUT.CMOT_FLOAT3, P.MP_EMISSIVE_COLOR)
save(M)
