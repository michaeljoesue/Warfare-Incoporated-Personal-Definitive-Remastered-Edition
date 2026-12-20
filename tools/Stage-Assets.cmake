# Keep the build-tree copy consistent with the portable game. The old
# scenery can still be present in a checkout with a pre-transition library.
file(COPY "${SOURCE}/" DESTINATION "${DESTINATION}"
    PATTERN "terrain" EXCLUDE
    REGEX "\\.[tT][cC]$" EXCLUDE
    REGEX "/([Tt]ree[0-9]*|[Pp]lant[0-9]*|[Rr]ocks|desertforbox)\\.(bmp|png|act)$" EXCLUDE)
