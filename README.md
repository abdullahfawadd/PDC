# RouteOptima | Group 16

[Open GPU notebook](https://colab.research.google.com/github/abdullahfawadd/PDC/blob/main/RouteOptima.ipynb)

![Dispatch dashboard](dashboard.png)

## Demo
Run `python -m http.server 8080 --bind 127.0.0.1` here and open http://127.0.0.1:8080. Select vans 1–500, click a stop to highlight it, switch to fleet coverage or export the 20,000-row CSV. The dashboard reads a saved plan. Import another plan.json to compare runs.

## Reproduce
From this directory on Linux with MPICH, GCC and Python 3:

```sh
mpicxx -std=c++17 -O3 -fopenmp -DMPI_RUN route.cpp -o route
OMP_NUM_THREADS=2 mpiexec -n 2 ./route 52
python3 verify.py
```

For OpenMP alone use `g++ -std=c++17 -O3 -fopenmp route.cpp -o route` and run directly. On Windows with MinGW use route.exe. Seed defaults to 52. Each run overwrites plan.json. For UI tests install Python playwright and Chrome, then run python test_ui.py.

In Colab select a GPU runtime and run both cells. The notebook uses two Open MPI processes sharing a single GPU, downloads public sources, compiles with nvcc, verifies results and downloads plan.json. GPU availability varies. Colab Tesla T4 measured 4.10276 s with two ranks. The downloaded plan passed verify.py locally. This includes GPU initialization and is slower than the local CPU measurement on different hardware. plan.json contains that GPU result and mpi.json the WSL result. Run python standalone.py to package a double-clickable offline RouteOptima.html. The generated concept.png is an illustration, while dashboard.png is the running interface.

## Method and assumptions
1. The supplied city.txt contains 4,931 nodes and 7,183 directed edges. Dynamic OpenMP scheduling distributes Dijkstra searches from all nodes including two depots. Predecessors reconstruct the street geometry.
2. Sample road nodes with replacement. Vans leave at 06:00, travel at 6 m/s and spend 60 seconds per parcel. Two-hour service-start windows open in 15-minute waves from 06:00 through 06:45. Waiting is allowed.
3. Sort into 125 m vertical strips, then by north/south position. Assign 40 parcels per van and one depot per half of the fleet. Assignments remain fixed. This heuristic optimizes visit order without guaranteeing a global minimum.
4. Each MPI rank evolves eight permutations per van over 25 generations. Keep two elites, cross a prefix with the other parent's remaining sequence and mutate by swapping stops. Every five generations send elite routes around a ring. Gather winners per van at rank zero. Fitness adds road meters and a one-million-meter penalty per late stop plus 100 meters per late second. The baseline field is penalized cost.
5. CUDA expands node distances into 400 million floats (1.6 GB per rank) and scores all 4,000 candidates per generation per rank. CPU builds index the node matrix directly. Dynamic OpenMP 2-opt tests segment reversals over four passes with full directed cost recomputation.
6. The solver rejects duplicates and lateness. verify.py independently replays directed road edges, travel times, service, waits, return legs and checks exact parcel ID coverage. Windows come from the exported plan.

## Measurement
Debian WSL, MPICH, two local ranks with two threads each, seed 52. Solver reported 2.8005 seconds for 3,168.3 km with all 20,000 deliveries within windows. This is one CPU run, including graph loading and plan generation through route serialization, excluding compilation, MPI startup, preprocessing and independent validation. An earlier CPU version duplicated the parcel matrix and took 157.28 seconds under memory pressure.

## Data
© [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), ODbL 1.0. Derived road data distributed under ODbL. To regenerate, download [Geofabrik Monaco](https://download.geofabrik.de/europe/monaco-latest.osm.pbf) as city.pbf, install osmium and networkx with pip and run python prepare.py. Latest data may change. The model uses the largest strongly connected component of selected road classes, approximate projected lengths and basic one-way rules. It omits traffic and turn restrictions. For coursework only.


## Hosted 3D dispatch
[Open RouteOptima](https://routeoptima-pdc.vercel.app). Select a van or a planned stop. Zoom to separate markers. Co-located parcels share a point. Fleet searches vans and parcel numbers. Analytics switches between verified CPU and GPU runs.

Run the Colab notebook to generate another plan. The result link carries compressed JSON in a browser URL fragment. The dashboard removes it after loading. Treat links as copies of the data. If notebook output restrictions prevent opening a large link, use Import plan with the downloaded JSON. No shared server storage. Colab execution starts manually and depends on GPU availability.

The hosted map requires WebGL2 and network access. MapLibre GL JS 5.6.2 with Esri World Imagery, Lucide 0.468.0 icons and OSM buildings. Run buildings.py with the same PBF to recreate the building layer. Missing heights use levels times 3 m or 12 m. No live GPS or terrain survey. The offline HTML retains a simpler vector map. Van artwork is illustrative.
