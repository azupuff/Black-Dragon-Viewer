"""Exercise the actual loader math using the build's GLM headers, without an upload."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
loader = (root / 'indra/newview/gltf/llgltfloader.cpp').read_text()


def snippet(start, end):
    begin = loader.index(start)
    return loader[begin:loader.index(end, begin)]


constants = snippet('static const glm::mat4 coord_system_rotation(', 'static const S32 VERTEX_SPLIT')
scene = snippet('glm::mat4 rotation = coord_system_rotation;', 'mTransform = LLMatrix4')
vertex = snippet('glm::mat4 vertex_transform = coord_system_rotation;', '// Check if we have a negative scale')
program = """
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cassert>
""" + constants + """
int main() {
    using namespace glm;
    const mat4 identity(1.f);
    auto parent = rotate(translate(identity,vec3(2,-3,4)),.73f,normalize(vec3(1,2,-1)));
    auto child = rotate(identity,.32f,vec3(0,1,0));
    for(bool mApplyXYRotation : {false,true}) {
        mat4 axes = mApplyXYRotation ? coord_system_rotationxy*coord_system_rotation : coord_system_rotation;
        for (mat4 hierarchy_transform : {identity, parent*child, scale(parent*child,vec3(2,3,4)), scale(child,vec3(-2,1,3))}) {
            """ + scene + """
            if(hierarchy_transform==identity) assert(combined==identity);
            for (int skinIdx : {-1,0}) {
                """ + vertex + """
                if(skinIdx<0) assert(vertex_transform==axes);
                auto world = (skinIdx<0 ? combined : identity) * vertex_transform;
                mat4 expected = axes*hierarchy_transform;
                for(int i=0;i<4;++i) assert(length(world[i]-expected[i])<1.e-5f);
                mat3 normal = transpose(inverse(mat3(vertex_transform)));
                if (skinIdx<0) normal=transpose(inverse(mat3(combined)))*normal;
                assert(length((normal-transpose(inverse(mat3(expected))))*vec3(1,2,3))<1.e-5f);
            }
        }
    }
}
"""
with tempfile.TemporaryDirectory() as tmp:
    test = Path(tmp) / 'axes'
    subprocess.run(['clang++', '-std=c++20', '-include', 'initializer_list',
                    '-I', root / 'build-darwin-arm64/packages/include', '-x', 'c++', '-', '-o', test],
                   input=program, text=True, check=True)
    subprocess.run([test], check=True)
print('Passed GLB local axes, world transforms and normals for static and skinned meshes with both XY settings')
