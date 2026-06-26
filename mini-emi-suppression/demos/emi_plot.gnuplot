set terminal png size 1200,800
set output "emi_demo.png"
set logscale x
set grid
set title "EMI Suppression - Insertion Loss vs Frequency"
set xlabel "Frequency (Hz)"
set ylabel "Insertion Loss (dB)"
plot "il_sweep.dat" using 1:2 with lines title "LC Filter" lw 2
