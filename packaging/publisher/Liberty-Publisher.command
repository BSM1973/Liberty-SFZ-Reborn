#!/bin/bash
set -euo pipefail
umask 077
cd "$(dirname "$0")"
keys="$HOME/Library/Application Support/Liberty Music Software/SFZ Reborn Publisher/Keys"
private="$keys/PublisherPrivateKey.pem"
public="$keys/PublisherPublicKey.pem"

choose_folder() {
    osascript - "$1" <<'APPLESCRIPT'
on run argv
    return POSIX path of (choose folder with prompt (item 1 of argv))
end run
APPLESCRIPT
}

printf '\nLiberty SFZ Reborn · Éditeur de librairies\n\n1. Préparer ou retrouver ma clé publique\n2. Créer une librairie et son installateur Mac\n'
read -r -p "Choix (1 ou 2) : " choice
case "$choice" in
1)
    mkdir -p "$keys"
    if [[ ! -s "$private" && ! -e "$public" && ! -e "$private" ]]; then
        scratch=$(mktemp -d "$keys/creation.XXXXXXXX")
        trap 'rm -rf "$scratch"' EXIT
        printf '\nChoisis un mot de passe pour protéger ta clé privée. Conserve une sauvegarde de la clé et du mot de passe.\n'
        openssl genrsa -aes256 -out "$scratch/private.pem" 3072
        openssl rsa -in "$scratch/private.pem" -pubout -out "$scratch/public.pem"
        # Link without replacing an identity created in another invocation.
        ln "$scratch/private.pem" "$private"
        ln "$scratch/public.pem" "$public"
    elif [[ -s "$private" && ! -e "$public" ]]; then
        scratch=$(mktemp -d "$keys/export.XXXXXXXX")
        trap 'rm -rf "$scratch"' EXIT
        openssl rsa -in "$private" -pubout -out "$scratch/public.pem"
        ln "$scratch/public.pem" "$public"
    elif [[ ! -s "$private" || ! -s "$public" ]]; then
        printf 'La paire est incomplète. Restaure ta sauvegarde dans %s.\n' "$keys" >&2
        exit 1
    fi
    printf '\nFichier à transmettre pour la première version du lecteur : %s\nGarde PublisherPrivateKey.pem sur ta machine.\n' "$public"
    open -R "$public"
    ;;
2)
    if [[ ! -s "$private" ]]; then
        printf 'Prépare ta clé avec le choix 1, ou restaure ta clé existante.\n' >&2
        exit 1
    fi
    source_dir=$(choose_folder 'Choisis le dossier contenant les SFZ et leurs échantillons.')
    output_dir=$(choose_folder 'Choisis où écrire la librairie et son installateur.')
    python3 tools/publisher-mac.py "$source_dir" "$output_dir" "$private"
    open "$output_dir"
    ;;
*) printf 'Choix inconnu.\n' >&2; exit 1 ;;
esac
