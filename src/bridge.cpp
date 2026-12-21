#include "bridge.h"
#include <queue>
#include <utility>

std::vector<Bridge> bridges;



void SetBridgeActivated(Bridge& bridge, bool activated)
{
    if (bridge.activated == activated) return;

    bridge.activated = activated;
    bridge.timer = 0.0f;
}

std::vector<Vector2> FindConnectedBridgeTiles(
    int startX,
    int startY,
    const Color* pixels,
    int width,
    int height,
    Color bridgeColor,
    Color bridgeStartColor,
    Color elevatedBridgeColor,
    Color bridgeAnchorColor,
    std::vector<bool>& visited)
{
    std::vector<Vector2> connectedTiles;

    const int dx[4] = { 1, -1, 0, 0 };
    const int dy[4] = { 0, 0, 1, -1 };

    auto MatchesColor = [](Color a, Color b)
    {
        return a.r == b.r &&
               a.g == b.g &&
               a.b == b.b;
    };

    auto BFS = [&](int sx, int sy)
    {
        std::queue<std::pair<int, int>> queue;

        queue.push({sx, sy});
        visited[sy * width + sx] = true;

        while (!queue.empty())
        {
            auto [x, y] = queue.front();
            queue.pop();

            connectedTiles.push_back({
                static_cast<float>(x),
                static_cast<float>(y)
            });

            for (int i = 0; i < 4; i++)
            {
                int nx = x + dx[i];
                int ny = y + dy[i];

                if (nx < 0 || nx >= width ||
                    ny < 0 || ny >= height)
                    continue;

                int index = ny * width + nx;

                if (visited[index]) continue;

                Color pixel = pixels[index];

                // All four colors belong to the bridge
                if (pixel.a == 0 ||
                    (!MatchesColor(pixel, bridgeColor) &&
                    !MatchesColor(pixel, bridgeStartColor) &&
                    !MatchesColor(pixel, elevatedBridgeColor) &&
                    !MatchesColor(pixel, bridgeAnchorColor)))
                    continue;

                visited[index] = true;

                queue.push({nx, ny});
            }
        }
    };

    // Discover the entire bridge
    BFS(startX, startY);

    // Look for a designated starting tile
    int markerX = -1;
    int markerY = -1;

    for (Vector2 coord : connectedTiles)
    {
        int x = static_cast<int>(coord.x);
        int y = static_cast<int>(coord.y);

        if (MatchesColor(pixels[y * width + x], bridgeStartColor))
        {
            markerX = x;
            markerY = y;
            break;
        }
    }

    // Reorder tiles by starting the BFS from the marker
    if (markerX != -1 &&
        (markerX != startX || markerY != startY))
    {
        // Reset visited for this bridge only
        for (Vector2 coord : connectedTiles)
        {
            int x = static_cast<int>(coord.x);
            int y = static_cast<int>(coord.y);

            visited[y * width + x] = false;
        }

        connectedTiles.clear();

        BFS(markerX, markerY);
    }

    return connectedTiles;
}