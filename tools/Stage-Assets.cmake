# Keep the build-tree copy consistent with the portable game. The old
# scenery can still be present in a checkout with a pre-transition library.
file(COPY "${SOURCE}/" DESTINATION "${DESTINATION}"
    PATTERN "terrain" EXCLUDE
    REGEX "/structures/(generator|yard|barracks)/[Ii]cons(/|$)" EXCLUDE
    REGEX "/classic/(HQ|HRC|Reactor)\\.anir[_.]" EXCLUDE
    REGEX "/hd/(hq|hrc2?|reactor)\\.hdp$" EXCLUDE
    REGEX "/icons/(hires/)?(Headquarters|HumanResourceCenter|Reactor)\\.png$" EXCLUDE
    REGEX "/sequences/((hq|hrc|reactor)(/|\\.amx$)|upgrades/ahrc\\.png$)" EXCLUDE
    REGEX "\\.[tT][cC]$" EXCLUDE
    REGEX "/[Gg]alax(ite)?([1-3][abc])?\\.(bmp|png|act)$" EXCLUDE
    REGEX "/([Tt]ree[0-9]*|[Pp]lant[0-9]*|[Rr]ocks|desertforbox)\\.(bmp|png|act)$" EXCLUDE)
