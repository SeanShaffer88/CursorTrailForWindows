#include "shader.hpp"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3dcompiler.h>
#include <cstring>
#include <iostream>

int main() {
    struct Shader { const char* name; const char* target; };
    const Shader shaders[] = {{"VSMain", "vs_4_0"}, {"PSMain", "ps_4_0"}};
    int failures = 0;
    for (const auto& shader : shaders) {
        ID3DBlob* code = nullptr;
        ID3DBlob* diagnostics = nullptr;
        HRESULT hr = D3DCompile(ct::kShader, std::strlen(ct::kShader), "CursorTrail", nullptr, nullptr,
                                shader.name, shader.target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &diagnostics);
        if (diagnostics) {
            std::cerr.write(static_cast<const char*>(diagnostics->GetBufferPointer()), diagnostics->GetBufferSize());
            diagnostics->Release();
        }
        if (FAILED(hr) || !code) {
            std::cerr << shader.name << " failed to compile (HRESULT " << std::hex << hr << ")\n";
            ++failures;
        } else {
            std::cout << shader.name << " compiled as " << shader.target << '\n';
        }
        if (code) code->Release();
    }
    return failures ? 1 : 0;
}
