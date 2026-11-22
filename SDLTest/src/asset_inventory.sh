#!/bin/sh
# Phase 0.1 of the asset refactor: counts every call into the asset managers.
# Usage: sh asset_inventory.sh <source folder> > asset_inventory_<project>.md
# It matches calls written as Manager::getInstance()->method(...) on one line;
# calls through a stored pointer or split over several lines are not counted.
SRC="${1:-.}"

section() {
    title="$1"; pattern="$2"
    echo "## $title"
    echo
    hits=$(grep -rEn --include='*.cpp' --include='*.h' --include='*.hpp' "$pattern" "$SRC" 2>/dev/null)
    if [ -z "$hits" ]; then echo "none"; echo; return; fi
    echo "Total: $(echo "$hits" | wc -l)"
    echo
    echo "| count | call |"
    echo "|---|---|"
    echo "$hits" | grep -oE "$pattern" | sed -E 's/[[:space:]]+//g; s/^new/new /' | sort | uniq -c | sort -rn | awk '{c=$1; $1=""; sub(/^ /,""); print "| " c " | `" $0 "` |"}'
    echo
    echo "| file | count |"
    echo "|---|---|"
    echo "$hits" | cut -d: -f1 | sort | uniq -c | sort -rn | awk '{print "| " $2 " | " $1 " |"}'
    echo
}

echo "# Asset call-site inventory"
echo
echo "Source folder: $SRC"
echo
section "TextureManager" 'TextureManager::getInstance\(\)[[:space:]]*->[[:space:]]*(loadFromFolder|load|unload|getTexture|get)[[:space:]]*\('
section "FontManager" 'FontManager::(getInstance\(\)[[:space:]]*->[[:space:]]*(loadFont|getFont|unloadFontFamily|unloadAllFonts|createTextTexture)|getFontKey)[[:space:]]*\('
section "AudioManager" 'AudioManager::getInstance\(\)[[:space:]]*->[[:space:]]*(load|unload|play|stopAll|stop|setVolume|getVolume|isPlaying|getAudioClip)[[:space:]]*\('
section "AudioPlayer (new)" 'new[[:space:]]+AudioPlayer[[:space:]]*\('
section "DataAssetManager" 'DataAssetManager::getInstance\(\)[[:space:]]*->[[:space:]]*(addDataAsset|removeDataAsset|getDataAsset)[[:space:]]*\('
section "SceneTransitionManager" 'SceneTransitionManager::getInstance\(\)|requestTransition[[:space:]]*\('
section "Shimmer / shaders" 'ShaderManager::getInstance\(\)|setShimmer(FromTexture|Timing|Style)?[[:space:]]*\(|setLit[[:space:]]*\('
