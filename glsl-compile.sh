#!/bin/bash

set +e
cd "$(dirname "$0")" || exit

dirInclude="shaders/include"
dirIn="shaders/src"
dirOut="shaders/out"
dirCache="shaders/cache"
ext=".spv"

echo "-- Shader Compilati// mandelbrot ascii -- g++ -std=c++17 -O2 mandel.cpp -o mandel -lm
// stdin cmds: + zoom in | - zoom out | w a s d pan | r reset | q quit
#include<cstdio>
#include<cmath>
#include<utility>
#define l1 template
#define Il1 return
#define lIl constexpr
#define OO0 putchar
#define O1O for
#define l0l typedef
#define OOl double
#define Ol1 static
#define lO0 sizeof
#define II0 decltype(auto)
#define O0l operator
#define l11 getchar
#define IlO printf
#define Oll std::forward
#define lOl "+-wasdr"
#define Il_ "[%.10g %.10g %.3g]\n"
                                                                           l0l
                                                                           int    l
                                                                           ;    l0l

                                                                       OOl  D ;  l1 <  l
                                                                  ...  I  >  struct   lI   {
                                                                Ol1   lIl   char   O  <:  lO0  ...
                                                            (I ) + 1:> = { char( I ^ 90) ... , 0
                                                         } ; }  ;  lIl   auto  O0  = lI  < 122  ,
                                                          116 , 96 , 119 , 103 , 113 , 112 , 121  ,
                                                       127 ,  26 >  :: O  ;  l1  < class   F >  struct
                                                       IIl { F  f ; l1 < class ... A > II0  O0l (  )
                                       ( A  &&        ... a ) const { Il1  f ( * this , Oll < A >  (
                                   a) ... ) ; } }     ;  l1 < class  F > IIl ( F ) -> IIl < F > ;  D
                                  DX<: 7 :> = { 0 ,  0, 0, -1 , 0, 1, 0 }, DY<: 7 :>= {0 , 0, 1, 0 ,
                                - 1 , 0 , 0 } , lIIl <:7 :> = { .5 , 2 , 1 ,1 , 1 , 1 , 1 } ;  auto
                                Hl= IIl { [ ] ( auto &s , const  char * k , l c ) -> l { Il1 * k ?
*k - c? 1 +s ( k+ 1 ,c ) :0 : 0; } };  auto  lIlI= [ ]( D  x, D  y, D  s) -> l{ l  N= 40 +( l )
                                (16 * log2( 3 /s ) ) ;N < 16&& ( N =16 ) ; O1O ( l  j= 0 ;j < 24 ;
                                ++ j , OO0 ( 10 )  ) O1O( l  i =0 ; i <72 ; ++ i ){ D  a =x + ( i -
                                  36) * s /72 , b =  y- (j - 12) * s/ 36 ,u = 0, v =0 , t; l  k= 0 ;
                                   {O1O ( ; k < N     &&u *u +v * v< 4; ++ k) t= u *u -v * v+ a, v =
                                       2 * u *        v+ b , u = t ; } OO0 (O0 <: k * 9 / N :> ) ; }
                                                       Il1 IlO ( Il_ , x , y ,s ) ; } ;  l  main ( )
                                                       {D  x =- .5 ,y = 0, s =3 ; l c , m; lIlI (x , y
                                                          ,s ) ;  O1O ( ;( c = l11 ( )) >= 0 && c -
                                                         113; ) (m = Hl (lOl , c )) < 7 &&( m > 5
                                                            ?( x =- .5 ,y = 0, s =3 ) :( x += DX
                                                                <:m :> * s /4 , y += DY<: m :> * s
                                                                  /4 , s *= lIIl <: m :> ) ,
                                                                       lIlI( x , y , s )

                                                                           )      ;
                                                                           Il1    0
                                                                           ;     }on"

start=$(date +%s.%N)

mkdir -p "$dirOut"

success=0
skip=0
fail=0

mapfile -t files < <(find "$dirIn" -maxdepth 1 -type f | sort)
mapfile -t fileIncludes < <(find "$dirInclude" -maxdepth 1 -type f | sort)

len=${#files[@]}
lenInclude=${#fileIncludes[@]}

for ((file=0; file<lenInclude; file++)); do
    target="${fileIncludes[$file]}"
    name=$(basename "$target")
    cache="$dirCache/include/$name.cache"

    if ! test -f "$cache" || [ "$(diff "$cache" "$target" | wc -l)" -gt 0 ]; then
        printf "\033[33m# Include %s changed. Invalidating caches...\033[0m\n" "$name"
        for file in "$dirCache"/src/*; do rm "$file"; done
        break;
    fi;
done

mkdir -p "$dirCache/include"
mkdir -p "$dirCache/src"

for ((file=0; file<len; file++)); do
    target="${files[$file]}"
    name=$(basename "$target")
    cache="$dirCache/src/$name.cache"
    compiled="$dirOut/$name$ext"
    if test -f "$cache" && [ "$(diff "$cache" "$target" | wc -l)" -eq 0 ]; then
        printf "\033[33m# [%d/%d] %s Already Compiled. Skipping...\033[0m\n" "$((file+1))" "$len" "$name"
        ((skip++))
    elif glslc -O "$target" -I "$dirInclude" -o "$compiled"; then
        printf "\033[36m# [%d/%d] Compiling %s...\033[0m\n" "$((file+1))" "$len" "$name"
        cp "$target" "$cache"
        ((success++))
    else
        printf "\033[31m-- Failed to compile %s!\033[0m\n" "$name"
        ((fail++))
    fi
done

end=$(date +%s.%N)
elapsed=$(awk "BEGIN {printf \"%.2f\", $end - $start}")

printf -- "-- Shader Compilation Done (%ss), " "$elapsed"
printf "\033[36mSuccess %d\033[0m | " "$success"
printf "\033[33mSkip %d\033[0m | " "$skip"
printf "\033[31mFail %d\033[0m | " "$fail"
printf "Total %d\n" "$len"



for file in "$dirInclude"/*; do cp "$file" "$dirCache/include/$(basename "$file").cache"; done
