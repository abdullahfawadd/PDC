#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <numeric>
#include <omp.h>
#include <queue>
#include <random>
#ifdef MPI_RUN
#include <mpi.h>
#endif
#ifdef __CUDACC__
#include <cuda_runtime.h>
#define HD __host__ __device__
#define GPU(x)                                                                 \
  do {                                                                         \
    auto e = (x);                                                              \
    if (e != cudaSuccess) {                                                    \
      std::cerr << cudaGetErrorString(e);                                      \
      exit(2);                                                                 \
    }                                                                          \
  } while (0)
#else
#define HD
#endif
using namespace std;
constexpr int V = 500, K = 40, N = V * K, P = 8;
struct Order {
  int node, start, end;
};
struct Route {
  int id[K];
  float score;
};
HD float evaluate(Route &r, Order *o, float *m, float *d, int n, int depot) {
  float t = 0, total = 0;
  int prev = -1;
  for (int i : r.id) {
    float l = prev < 0
                  ? d[depot * n + o[i].node]
                  : (m ? m[prev * N + i] : d[o[prev].node * n + o[i].node]);
    total += l;
    t += l / 6;
    if (t < o[i].start)
      t = o[i].start;
    if (t > o[i].end)
      total += 1000000 + (t - o[i].end) * 100;
    t += 60;
    prev = i;
  }
  return total + d[o[prev].node * n + depot];
}
#ifdef __CUDACC__
__global__ void matrix(float *m, Order *o, float *d, int n) {
  int i = blockIdx.x * blockDim.x + threadIdx.x;
  if (i < N * N)
    m[i] = d[o[i / N].node * n + o[i % N].node];
}
__global__ void fitness(Route *r, Order *o, float *m, float *d, int n, int *a) {
  int i = blockIdx.x * blockDim.x + threadIdx.x;
  if (i < V * P)
    r[i].score = evaluate(r[i], o, m, d, n, a[i / P % 2]);
}
#endif
int main(int argc, char **argv) {
  int rank = 0, size = 1;
#ifdef MPI_RUN
  MPI_Init(&argc, &argv);
  MPI_Comm_rank(MPI_COMM_WORLD, &rank);
  MPI_Comm_size(MPI_COMM_WORLD, &size);
#endif
  double begin = omp_get_wtime();
  ifstream f("city.txt");
  int n, b;
  if (!(f >> n >> b))
    return 1;
  vector<int> x(n), y(n);
  for (int i = 0; i < n; i++)
    f >> x[i] >> y[i];
  using Edge = pair<float, int>;
  vector<vector<Edge>> g(n);
  while (b--) {
    int i, j;
    float w;
    f >> i >> j >> w;
    g[i].push_back({w, j});
  }
  vector<float> D(n * n, 1e20);
  vector<int> parent(n * n);
#pragma omp parallel for schedule(dynamic)
  for (int s = 0; s < n; s++) {
    auto d = D.data() + s * n;
    d[s] = 0;
    priority_queue<Edge, vector<Edge>, greater<Edge>> q;
    q.push({0, s});
    while (!q.empty()) {
      auto [l, i] = q.top();
      q.pop();
      if (l > d[i])
        continue;
      for (auto [w, j] : g[i])
        if (l + w < d[j]) {
          d[j] = l + w;
          parent[s * n + j] = i;
          q.push({d[j], j});
        }
    }
  }
  vector<int> idx(n);
  iota(idx.begin(), idx.end(), 0);
  sort(idx.begin(), idx.end(), [&](int i, int j) { return x[i] < x[j]; });
  int a[] = {idx[n / 4], idx[3 * n / 4]};
  mt19937 gen(argc > 1 ? atoi(argv[1]) : 52);
  vector<Order> o(N);
  vector<int> ids(N);
  iota(ids.begin(), ids.end(), 0);
  for (auto &z : o) {
    int start = gen() % 4 * 900;
    z = {int(gen() % n), start, start + 7200};
  }
  sort(ids.begin(), ids.end(), [&](int i, int j) {
    auto key = [&](int k) {
      int u = o[k].node;
      return pair<int, int>{x[u] / 125, y[u]};
    };
    return key(i) < key(j);
  });
  vector<Route> pop(V * P), best(V), incoming(V);
  for (int v = 0; v < V; v++) {
    auto r = &pop[v * P];
    copy_n(ids.begin() + ((v % 2) * 250 + v / 2) * K, K, r->id);
    stable_sort(r->id, r->id + K,
                [&](int i, int j) { return o[i].start < o[j].start; });
    for (int j = 1; j < P; j++) {
      r[j] = *r;
      shuffle(r[j].id, r[j].id + K, gen);
    }
  }
  float *m;
#ifdef __CUDACC__
  Order *go;
  float *gd;
  Route *gp;
  int *ga;
#define UP(ptr, src, len)                                                      \
  GPU(cudaMalloc(&ptr, len));                                                  \
  GPU(cudaMemcpy(ptr, src, len, cudaMemcpyHostToDevice))
  UP(go, o.data(), N * sizeof(Order));
  UP(gd, D.data(), n * n * sizeof(float));
  UP(ga, a, sizeof(a));
  GPU(cudaMalloc(&gp, V * P * sizeof(Route)));
  GPU(cudaMalloc(&m, sizeof(float) * N * N));
  matrix<<<(N * N + 255) / 256, 256>>>(m, go, gd, n);
#else
  m = nullptr; // CPU ranks share distances across parcels at the same node via
               // D.
#endif
  auto score = [&](Route &r, int v) {
    return evaluate(r, o.data(), m, D.data(), n, a[v % 2]);
  };
  vector<float> initial(V);
  for (int round = 0; round < 25; round++) {
#ifdef __CUDACC__
    GPU(cudaMemcpy(gp, pop.data(), sizeof(Route) * V * P,
                   cudaMemcpyHostToDevice));
    fitness<<<(V * P + 127) / 128, 128>>>(gp, go, m, gd, n, ga);
    GPU(cudaMemcpy(pop.data(), gp, sizeof(Route) * V * P,
                   cudaMemcpyDeviceToHost));
#else
#pragma omp parallel for
    for (int i = 0; i < V * P; i++)
      pop[i].score = score(pop[i], i / P);
#endif
#pragma omp parallel for schedule(dynamic)
    for (int v = 0; v < V; v++) {
      Route *r = &pop[v * P];
      if (!round)
        initial[v] = r->score;
      sort(r, r + P, [](auto &l, auto &h) { return l.score < h.score; });
      best[v] = r[0];
      mt19937 rng(12345 + rank * 100000 + round * V + v);
      for (int j = 2; j < P; j++) {
        int k = 1 + rng() % (K - 1);
        int cut = k;
        copy_n(r->id, k, r[j].id);
        for (int i : r[1].id)
          if (find(r->id, r->id + cut, i) == r->id + cut)
            r[j].id[k++] = i;
        swap(r[j].id[rng() % K], r[j].id[rng() % K]);
      }
    }
#ifdef MPI_RUN
    if (round % 5 == 4 && size > 1) {
      MPI_Sendrecv(best.data(), V * sizeof(Route), MPI_BYTE, (rank + 1) % size,
                   0, incoming.data(), V * sizeof(Route), MPI_BYTE,
                   (rank + size - 1) % size, 0, MPI_COMM_WORLD,
                   MPI_STATUS_IGNORE);
      for (int v = 0; v < V; v++)
        pop[v * P + P - 1] = incoming[v];
    }
#endif
  }
#ifdef MPI_RUN
  vector<Route> all(V * size);
  MPI_Gather(best.data(), V * sizeof(Route), MPI_BYTE, all.data(),
             V * sizeof(Route), MPI_BYTE, 0, MPI_COMM_WORLD);
  if (!rank)
    for (int i = V; i < V * size; i++)
      if (all[i].score < best[i % V].score)
        best[i % V] = all[i];
#endif
  if (!rank) {
#pragma omp parallel for schedule(dynamic)
    for (int v = 0; v < V; v++) {
      auto &r = best[v];
      auto cost = [&]() {
        float l = 0, t = 0;
        int u = a[v % 2];
        for (int i : r.id) {
          float w = D[u * n + o[i].node];
          l += w;
          t = max(t + w / 6, float(o[i].start));
          if (t > o[i].end)
            l += 1e6 + (t - o[i].end) * 100;
          t += 60;
          u = o[i].node;
        }
        return l + D[u * n + a[v % 2]];
      };
      for (int pass = 0; pass < 4; pass++)
        for (int i = 0; i < K; i++)
          for (int j = i + 2; j <= K; j++) {
            reverse(r.id + i, r.id + j);
            float c = cost();
            if (c < r.score)
              r.score = c;
            else
              reverse(r.id + i, r.id + j);
          }
    }
    ofstream out("plan.json");
    out << "{\"nodes\":[";
    for (int i = 0; i < n; i++)
      out << (i ? "," : "") << "[" << x[i] << "," << y[i] << "]";
    out << "],\"roads\":[";
    bool first = true;
    for (int i = 0; i < n; i++)
      for (auto [w, j] : g[i]) {
        if (!first)
          out << ",";
        first = false;
        out << "[" << i << "," << j << "]";
      }
    out << "],\"routes\":[";
    vector<int> seen(N);
    double total = 0;
    for (int v = 0; v < V; v++) {
      int depot = a[v % 2], u = depot;
      float t = 0, l = 0;
      vector<int> path{u};
      auto drive = [&](int z) {
        float w = D[u * n + z];
        l += w;
        t += w / 6;
        int k = path.size();
        for (int j = z; j != u; j = parent[u * n + j])
          path.push_back(j);
        reverse(path.begin() + k, path.end());
        u = z;
      };
      out << (v ? "," : "") << "{\"stops\":[";
      int k = 0;
      for (int i : best[v].id) {
        auto z = o[i];
        drive(z.node);
        t = max(t, float(z.start));
        if (++seen[i] != 1 || t > z.end)
          return 3;
        out << (k++ ? "," : "") << "[" << i << "," << u << "," << z.start << ","
            << z.end << "," << int(t) << "]";
        t += 60;
      }
      drive(depot);
      total += l;
      out << "],\"meters\":" << l << ",\"seconds\":" << int(t) << ",\"path\":[";
      k = 0;
      for (int i : path)
        out << (k++ ? "," : "") << i;
      out << "]}";
    }
    double seconds = omp_get_wtime() - begin;
    out << "],\"seconds\":" << seconds << ",\"ranks\":" << size
        << ",\"threads\":" << omp_get_max_threads() << ",\"gpu\":"
#ifdef __CUDACC__
        << "true"
#else
        << "false"
#endif
        << ",\"baseline\":" << accumulate(initial.begin(), initial.end(), 0.)
        << "}";
    cout << total << " meters in " << seconds << " seconds\n";
  }
#ifdef MPI_RUN
  MPI_Finalize();
#endif
}
