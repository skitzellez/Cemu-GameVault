#pragma once

// Game Vault shader sharing (cdn.gamevault.fyi), Xbox app only.
// A Wii U game's shader list (<title>_shaders.bin) and D3D12 draw setups (<title>_d3d12recipes.bin) are the same on
// every console with this Cemu build, so players share them: before the game's caches open, entries other players
// sent are added (each one only once, so Cemu's own clean-up of unused setups is not undone), and while the game runs
// this console sends the entries it made itself. shader-share-off.txt in Cemu's data folder turns it off.

void GvShaderShare_Fetch(uint64 titleId);
void GvShaderShare_StartSender(uint64 titleId);
void GvShaderShare_Stop();

// LatteShaderCache.cpp
class FileCache;
FileCache* LatteShaderCache_GvOpenGeneric(uint64 titleId);
void LatteShaderCache_GvForEachShader(const std::function<void(uint64, uint64, const std::vector<uint8>&)>& fn);
