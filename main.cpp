#include <QApplication>
#include <QMainWindow>
#include <QWidget>
#include <QPainter>
#include <QPainterPath>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QKeyEvent>
#include <QMenuBar>
#include <QMenu>
#include <QAction>
#include <QActionGroup>
#include <QToolBar>
#include <QDialog>
#include <QSlider>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QDockWidget>
#include <QPushButton>
#include <QTextEdit>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSettings>
#include <QInputDialog>
#include <QMessageBox>
#include <QScrollBar>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QUrlQuery>
#include <QStatusBar>
#include <QProcess>
#include <QDir>
#include <QMap>
#include <QFile>
#include <QDebug>
#include <cmath>
#include <vector>
#include <algorithm>
#include <set>


struct Point3D {
    double x, y, z;
    Point3D(double x = 0, double y = 0, double z = 0) : x(x), y(y), z(z) {}
};

struct Point2D {
    int x, y;
    Point2D(int x = 0, int y = 0) : x(x), y(y) {}
};

struct DrawStroke {
    std::vector<Point2D> points;
    QColor color;
    int width;
    enum Type { PEN, LINE, RECTANGLE, CIRCLE, ERASER } type;
    Type toolType;
};

struct Edge {
    int start, end;
    Edge(int s, int e) : start(s), end(e) {}
};

struct Face {
    std::vector<int> vertices;
    Face(std::initializer_list<int> verts) : vertices(verts) {}
    Face(const std::vector<int>& verts) : vertices(verts) {}
};

struct Shape {
    std::vector<Point3D> vertices;
    std::vector<Edge> edges;
    std::vector<Face> faces;
    enum Type { POLYHEDRON, SPHERE } type = POLYHEDRON;
};

class ShapeDialog : public QDialog {
public:
    QSpinBox* segmentsSpinBox;
    QDoubleSpinBox* radiusSpinBox;
    QDoubleSpinBox* heightSpinBox;

    ShapeDialog(const QString& title, QWidget* parent = nullptr) : QDialog(parent) {
        setWindowTitle(title);
        QFormLayout* layout = new QFormLayout(this);
        
        segmentsSpinBox = new QSpinBox();
        segmentsSpinBox->setRange(3, 64);
        segmentsSpinBox->setValue(6);
        
        radiusSpinBox = new QDoubleSpinBox();
        radiusSpinBox->setRange(0.5, 10.0);
        radiusSpinBox->setValue(2.5);
        radiusSpinBox->setSingleStep(0.5);
        
        heightSpinBox = new QDoubleSpinBox();
        heightSpinBox->setRange(1.0, 10.0);
        heightSpinBox->setValue(4.0);
        heightSpinBox->setSingleStep(0.5);
        
        layout->addRow("Segments/Sides:", segmentsSpinBox);
        layout->addRow("Radius:", radiusSpinBox);
        layout->addRow("Height:", heightSpinBox);
        
        QDialogButtonBox* buttons = new QDialogButtonBox(
            QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        layout->addRow(buttons);
    }
};


class Renderer : public QWidget {
    Q_OBJECT

public:
    bool crossSectionEnabled = false;
    double planeX = 0, planeY = 0, planeZ = 0;
    double planeAngleX = 0, planeAngleY = 0;
    bool drawingMode = false;

private:
    double rotationX = 30, rotationY = 45;
    double zoom = 3.5;
    double cameraX = 0, cameraY = 0, cameraZ = 5;
    QPoint lastMousePos;
    std::vector<Shape> shapes;
    int selectedShapeIndex = -1;  // -1 means no shape selected
    bool darkTheme = false;
    bool gridEnabled = true;
    
    // Drawing
    std::vector<DrawStroke> drawnStrokes;
    DrawStroke currentStroke;
    std::vector<std::vector<DrawStroke>> undoStack;
    std::vector<std::vector<DrawStroke>> redoStack;
    bool isDrawing = false;
    QColor drawColor = Qt::red;
    int drawWidth = 3;
    DrawStroke::Type currentTool = DrawStroke::PEN;
    Point2D drawStartPoint;
    
    QColor bgColor = Qt::white;
    QColor gridColor = QColor(100, 100, 100);
    QColor edgeColor = Qt::black;
    QColor backEdgeColor = QColor(150, 150, 150);

    Point3D project(const Point3D& p) {
        double cosX = cos(rotationX * M_PI / 180);
        double sinX = sin(rotationX * M_PI / 180);
        double cosY = cos(rotationY * M_PI / 180);
        double sinY = sin(rotationY * M_PI / 180);

        double x1 = p.x;
        double y1 = p.y * cosX - p.z * sinX;
        double z1 = p.y * sinX + p.z * cosX;

        double x2 = x1 * cosY + z1 * sinY;
        double y2 = y1;
        double z2 = -x1 * sinY + z1 * cosY;

        double scale = zoom * 100 / (z2 + cameraZ + 10);
        return Point3D(width()/2 + x2 * scale, height()/2 - y2 * scale, z2);
    }

    void drawGrid(QPainter& p) {
        p.setPen(QPen(gridColor, 1));
        for (int i = -10; i <= 10; i++) {
            Point3D p1(-10, -2, i), p2(10, -2, i);
            Point3D proj1 = project(p1), proj2 = project(p2);
            p.drawLine(proj1.x, proj1.y, proj2.x, proj2.y);
            
            Point3D p3(i, -2, -10), p4(i, -2, 10);
            Point3D proj3 = project(p3), proj4 = project(p4);
            p.drawLine(proj3.x, proj3.y, proj4.x, proj4.y);
        }
    }

    void drawAxes(QPainter& p) {
        Point3D origin = project(Point3D(0, 0, 0));
        
        Point3D xAxis = project(Point3D(3, 0, 0));
        p.setPen(QPen(Qt::red, 3));
        p.drawLine(origin.x, origin.y, xAxis.x, xAxis.y);
        
        Point3D yAxis = project(Point3D(0, 3, 0));
        p.setPen(QPen(Qt::green, 3));
        p.drawLine(origin.x, origin.y, yAxis.x, yAxis.y);
        
        Point3D zAxis = project(Point3D(0, 0, 3));
        p.setPen(QPen(Qt::blue, 3));
        p.drawLine(origin.x, origin.y, zAxis.x, zAxis.y);
    }

    void drawShape(QPainter& p, const Shape& shape, bool isSelected = false) {
        std::set<int> visibleFaces;
        for (size_t i = 0; i < shape.faces.size(); i++) {
            const Face& face = shape.faces[i];
            if (face.vertices.size() < 3) continue;

            Point3D p0 = project(shape.vertices[face.vertices[0]]);
            Point3D p1 = project(shape.vertices[face.vertices[1]]);
            Point3D p2 = project(shape.vertices[face.vertices[2]]);

            double ux = p1.x - p0.x, uy = p1.y - p0.y;
            double vx = p2.x - p0.x, vy = p2.y - p0.y;
            double cross = ux * vy - uy * vx;

            if (cross < 0) {
                visibleFaces.insert(i);
            }
        }

        // For spheres, draw filled faces for smooth appearance
        if (shape.type == Shape::SPHERE) {
            // Keep antialiasing enabled for smoother edges
            p.setRenderHint(QPainter::Antialiasing, true);

            // Draw filled faces back-to-front for proper depth sorting
            struct FaceInfo {
                int index;
                double avgZ;
            };

            std::vector<FaceInfo> faceInfos;
            for (int idx : visibleFaces) {
                const Face& face = shape.faces[idx];
                if (face.vertices.size() < 3) continue;

                double totalZ = 0;
                for (int v : face.vertices) {
                    if (v >= 0 && v < (int)shape.vertices.size()) {
                        Point3D proj = project(shape.vertices[v]);
                        totalZ += proj.z;
                    }
                }
                double avgZ = totalZ / face.vertices.size();
                faceInfos.push_back({idx, avgZ});
            }

            std::sort(faceInfos.begin(), faceInfos.end(),
                [](const FaceInfo& a, const FaceInfo& b) { return a.avgZ > b.avgZ; });

            for (const auto& faceInfo : faceInfos) {
                const Face& face = shape.faces[faceInfo.index];
                if (face.vertices.size() < 3) continue;

                // Calculate face normal for shading
                Point3D v0 = shape.vertices[face.vertices[0]];
                Point3D v1 = shape.vertices[face.vertices[1]];
                Point3D v2 = shape.vertices[face.vertices[2]];

                // Compute normal vector
                double nx = (v1.y - v0.y) * (v2.z - v0.z) - (v1.z - v0.z) * (v2.y - v0.y);
                double ny = (v1.z - v0.z) * (v2.x - v0.x) - (v1.x - v0.x) * (v2.z - v0.z);
                double nz = (v1.x - v0.x) * (v2.y - v0.y) - (v1.y - v0.y) * (v2.x - v0.x);
                double len = sqrt(nx*nx + ny*ny + nz*nz);
                if (len > 0.0001) {
                    nx /= len; ny /= len; nz /= len;
                }

                // Simple lighting: light from top-right-front
                double lightX = 0.5, lightY = 0.7, lightZ = 0.5;
                len = sqrt(lightX*lightX + lightY*lightY + lightZ*lightZ);
                lightX /= len; lightY /= len; lightZ /= len;

                double brightness = std::max(0.3, nx * lightX + ny * lightY + nz * lightZ);
                brightness = std::min(1.0, brightness);

                QPolygonF polygon;
                for (int v : face.vertices) {
                    if (v >= 0 && v < (int)shape.vertices.size()) {
                        Point3D proj = project(shape.vertices[v]);
                        polygon << QPointF(proj.x, proj.y);
                    }
                }

                if (!polygon.isEmpty()) {
                    // Apply shading for 3D effect
                    QColor baseColor;
                    if (isSelected) {
                        // Highlight selected shapes with yellow/orange tint
                        baseColor = darkTheme ? QColor(255, 200, 100) : QColor(255, 220, 120);
                    } else {
                        baseColor = darkTheme ? QColor(160, 180, 220) : QColor(200, 220, 255);
                    }
                    int r = baseColor.red() * brightness;
                    int g = baseColor.green() * brightness;
                    int b = baseColor.blue() * brightness;
                    QColor fillColor(r, g, b);

                    p.setBrush(QBrush(fillColor));
                    p.setPen(Qt::NoPen);  // No outline for faster rendering
                    p.drawPolygon(polygon);
                }
            }
            return;  // Don't draw edges for spheres
        }

        // For polyhedrons (cube, pyramid), draw edges as before
        struct EdgeInfo {
            const Edge* edge;
            double avgZ;
            bool isVisible;
        };

        std::vector<EdgeInfo> edgeInfos;
        
        for (const auto& edge : shape.edges) {
            if (edge.start < 0 || edge.start >= (int)shape.vertices.size() ||
                edge.end < 0 || edge.end >= (int)shape.vertices.size()) {
                continue;
            }
            
            Point3D p1 = project(shape.vertices[edge.start]);
            Point3D p2 = project(shape.vertices[edge.end]);
            double avgZ = (p1.z + p2.z) / 2.0;
            
            bool isVisible = false;
            for (size_t i = 0; i < shape.faces.size(); i++) {
                if (visibleFaces.find(i) == visibleFaces.end()) continue;
                
                const Face& face = shape.faces[i];
                int startCount = 0, endCount = 0;
                for (int v : face.vertices) {
                    if (v == edge.start) startCount++;
                    if (v == edge.end) endCount++;
                }
                
                if (startCount > 0 && endCount > 0) {
                    isVisible = true;
                    break;
                }
            }
            
            edgeInfos.push_back({&edge, avgZ, isVisible});
        }
        
        std::sort(edgeInfos.begin(), edgeInfos.end(),
            [](const EdgeInfo& a, const EdgeInfo& b) { return a.avgZ > b.avgZ; });
        
        for (const auto& info : edgeInfos) {
            Point3D p1 = project(shape.vertices[info.edge->start]);
            Point3D p2 = project(shape.vertices[info.edge->end]);

            if (info.isVisible) {
                if (isSelected) {
                    // Highlight selected shapes with bright orange/yellow edges
                    p.setPen(QPen(QColor(255, 165, 0), 3, Qt::SolidLine, Qt::RoundCap));
                } else {
                    p.setPen(QPen(edgeColor, 2, Qt::SolidLine, Qt::RoundCap));
                }
            } else {
                if (isSelected) {
                    p.setPen(QPen(QColor(200, 130, 0), 2, Qt::DashLine, Qt::RoundCap));
                } else {
                    p.setPen(QPen(backEdgeColor, 1, Qt::DashLine, Qt::RoundCap));
                }
            }

            p.drawLine(p1.x, p1.y, p2.x, p2.y);
        }
    }

    void drawCrossSection(QPainter& p) {
        double nx = sin(planeAngleY * M_PI / 180) * cos(planeAngleX * M_PI / 180);
        double ny = sin(planeAngleX * M_PI / 180);
        double nz = cos(planeAngleY * M_PI / 180) * cos(planeAngleX * M_PI / 180);
        double len = sqrt(nx*nx + ny*ny + nz*nz);
        if (len > 0.001) {
            nx /= len; ny /= len; nz /= len;
        } else {
            ny = 1.0;
        }

        p.setPen(QPen(QColor(0, 150, 255, 150), 1));
        for (int i = -5; i <= 5; i++) {
            for (int j = -5; j <= 5; j++) {
                Point3D center(planeX, planeY, planeZ);
                Point3D u, v;
                
                if (fabs(ny) < 0.9) {
                    u = Point3D(0, 1, 0);
                } else {
                    u = Point3D(1, 0, 0);
                }
                
                v.x = ny * u.z - nz * u.y;
                v.y = nz * u.x - nx * u.z;
                v.z = nx * u.y - ny * u.x;
                len = sqrt(v.x*v.x + v.y*v.y + v.z*v.z);
                v.x /= len; v.y /= len; v.z /= len;
                
                u.x = ny * v.z - nz * v.y;
                u.y = nz * v.x - nx * v.z;
                u.z = nx * v.y - ny * v.x;
                len = sqrt(u.x*u.x + u.y*u.y + u.z*u.z);
                u.x /= len; u.y /= len; u.z /= len;

                if (i != 5) {
                    Point3D p1(center.x + i*0.5*u.x + j*0.5*v.x,
                              center.y + i*0.5*u.y + j*0.5*v.y,
                              center.z + i*0.5*u.z + j*0.5*v.z);
                    Point3D p2(center.x + (i+1)*0.5*u.x + j*0.5*v.x,
                              center.y + (i+1)*0.5*u.y + j*0.5*v.y,
                              center.z + (i+1)*0.5*u.z + j*0.5*v.z);
                    Point3D proj1 = project(p1);
                    Point3D proj2 = project(p2);
                    p.drawLine(proj1.x, proj1.y, proj2.x, proj2.y);
                }
                
                if (j != 5) {
                    Point3D p1(center.x + i*0.5*u.x + j*0.5*v.x,
                              center.y + i*0.5*u.y + j*0.5*v.y,
                              center.z + i*0.5*u.z + j*0.5*v.z);
                    Point3D p2(center.x + i*0.5*u.x + (j+1)*0.5*v.x,
                              center.y + i*0.5*u.y + (j+1)*0.5*v.y,
                              center.z + i*0.5*u.z + (j+1)*0.5*v.z);
                    Point3D proj1 = project(p1);
                    Point3D proj2 = project(p2);
                    p.drawLine(proj1.x, proj1.y, proj2.x, proj2.y);
                }
            }
        }

        for (const auto& shape : shapes) {
            std::vector<Point3D> intersections;
            
            for (const auto& edge : shape.edges) {
                if (edge.start < 0 || edge.start >= (int)shape.vertices.size() ||
                    edge.end < 0 || edge.end >= (int)shape.vertices.size()) {
                    continue;
                }
                
                const Point3D& v1 = shape.vertices[edge.start];
                const Point3D& v2 = shape.vertices[edge.end];
                
                double d1 = nx * (v1.x - planeX) + ny * (v1.y - planeY) + nz * (v1.z - planeZ);
                double d2 = nx * (v2.x - planeX) + ny * (v2.y - planeY) + nz * (v2.z - planeZ);
                
                if (fabs(d1 - d2) > 1e-6 && d1 * d2 < 0) {
                    double t = d1 / (d1 - d2);
                    Point3D intersection(
                        v1.x + t * (v2.x - v1.x),
                        v1.y + t * (v2.y - v1.y),
                        v1.z + t * (v2.z - v1.z)
                    );
                    intersections.push_back(intersection);
                }
            }

            std::vector<Point3D> unique;
            for (const auto& pt : intersections) {
                bool isDuplicate = false;
                for (const auto& upt : unique) {
                    double dist = sqrt(pow(pt.x - upt.x, 2) + pow(pt.y - upt.y, 2) + pow(pt.z - upt.z, 2));
                    if (dist < 0.01) {
                        isDuplicate = true;
                        break;
                    }
                }
                if (!isDuplicate) unique.push_back(pt);
            }

            if (unique.size() < 3) continue;

            Point3D center(0, 0, 0);
            for (const auto& pt : unique) {
                center.x += pt.x;
                center.y += pt.y;
                center.z += pt.z;
            }
            center.x /= unique.size();
            center.y /= unique.size();
            center.z /= unique.size();

            // Calculate plane basis vectors for proper 2D projection
            Point3D u, v;
            if (fabs(ny) < 0.9) {
                u = Point3D(0, 1, 0);
            } else {
                u = Point3D(1, 0, 0);
            }

            v.x = ny * u.z - nz * u.y;
            v.y = nz * u.x - nx * u.z;
            v.z = nx * u.y - ny * u.x;
            double vlen = sqrt(v.x*v.x + v.y*v.y + v.z*v.z);
            v.x /= vlen; v.y /= vlen; v.z /= vlen;

            u.x = ny * v.z - nz * v.y;
            u.y = nz * v.x - nx * v.z;
            u.z = nx * v.y - ny * v.x;
            double ulen = sqrt(u.x*u.x + u.y*u.y + u.z*u.z);
            u.x /= ulen; u.y /= ulen; u.z /= ulen;

            std::sort(unique.begin(), unique.end(), [&](const Point3D& a, const Point3D& b) {
                Point3D va(a.x - center.x, a.y - center.y, a.z - center.z);
                Point3D vb(b.x - center.x, b.y - center.y, b.z - center.z);

                // Project onto plane basis vectors to get 2D coordinates
                double aU = va.x * u.x + va.y * u.y + va.z * u.z;
                double aV = va.x * v.x + va.y * v.y + va.z * v.z;
                double bU = vb.x * u.x + vb.y * u.y + vb.z * u.z;
                double bV = vb.x * v.x + vb.y * v.y + vb.z * v.z;

                // Calculate angles in 2D plane
                double angleA = atan2(aV, aU);
                double angleB = atan2(bV, bU);
                return angleA < angleB;
            });

            p.setPen(QPen(Qt::red, 4));
            for (const auto& pt : unique) {
                Point3D proj = project(pt);
                p.drawEllipse(QPointF(proj.x, proj.y), 4, 4);
            }

            QPolygonF polygon;
            for (const auto& pt : unique) {
                Point3D proj = project(pt);
                polygon << QPointF(proj.x, proj.y);
            }
            p.setPen(QPen(Qt::red, 3));
            p.setBrush(QBrush(QColor(255, 0, 0, 80)));
            p.drawPolygon(polygon);
        }
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.fillRect(rect(), bgColor);

        if (gridEnabled) {
            drawGrid(painter);
        }
        
        drawAxes(painter);

        for (size_t i = 0; i < shapes.size(); i++) {
            bool isSelected = (static_cast<int>(i) == selectedShapeIndex);
            drawShape(painter, shapes[i], isSelected);
        }

        if (crossSectionEnabled) {
            drawCrossSection(painter);
        }

        painter.setRenderHint(QPainter::Antialiasing, true);
        for (const auto& stroke : drawnStrokes) {
            if (stroke.points.size() < 1) continue;
            
            if (stroke.toolType == DrawStroke::PEN) {
                if (stroke.points.size() < 2) continue;
                QPainterPath path;
                path.moveTo(stroke.points[0].x, stroke.points[0].y);
                
                for (size_t i = 1; i < stroke.points.size(); i++) {
                    if (i == stroke.points.size() - 1) {
                        path.lineTo(stroke.points[i].x, stroke.points[i].y);
                    } else {
                        QPointF p1(stroke.points[i].x, stroke.points[i].y);
                        QPointF p2(stroke.points[i+1].x, stroke.points[i+1].y);
                        QPointF midPoint((p1.x() + p2.x()) / 2, (p1.y() + p2.y()) / 2);
                        path.quadTo(p1, midPoint);
                    }
                }
                painter.setPen(QPen(stroke.color, stroke.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                painter.drawPath(path);
            }
            else if (stroke.toolType == DrawStroke::LINE && stroke.points.size() >= 2) {
                painter.setPen(QPen(stroke.color, stroke.width, Qt::SolidLine, Qt::RoundCap));
                painter.drawLine(stroke.points[0].x, stroke.points[0].y,
                               stroke.points.back().x, stroke.points.back().y);
            }
            else if (stroke.toolType == DrawStroke::RECTANGLE && stroke.points.size() >= 2) {
                painter.setPen(QPen(stroke.color, stroke.width, Qt::SolidLine, Qt::RoundCap));
                painter.setBrush(Qt::NoBrush);
                int x1 = stroke.points[0].x;
                int y1 = stroke.points[0].y;
                int x2 = stroke.points.back().x;
                int y2 = stroke.points.back().y;
                painter.drawRect(QRect(QPoint(x1, y1), QPoint(x2, y2)));
            }
            else if (stroke.toolType == DrawStroke::CIRCLE && stroke.points.size() >= 2) {
                painter.setPen(QPen(stroke.color, stroke.width, Qt::SolidLine, Qt::RoundCap));
                painter.setBrush(Qt::NoBrush);
                int x1 = stroke.points[0].x;
                int y1 = stroke.points[0].y;
                int x2 = stroke.points.back().x;
                int y2 = stroke.points.back().y;
                painter.drawEllipse(QRect(QPoint(x1, y1), QPoint(x2, y2)));
            }
        }
        
        if (isDrawing && currentStroke.points.size() >= 1) {
            if (currentStroke.toolType == DrawStroke::PEN && currentStroke.points.size() >= 2) {
                QPainterPath path;
                path.moveTo(currentStroke.points[0].x, currentStroke.points[0].y);
                for (size_t i = 1; i < currentStroke.points.size(); i++) {
                    if (i == currentStroke.points.size() - 1) {
                        path.lineTo(currentStroke.points[i].x, currentStroke.points[i].y);
                    } else {
                        QPointF p1(currentStroke.points[i].x, currentStroke.points[i].y);
                        QPointF p2(currentStroke.points[i+1].x, currentStroke.points[i+1].y);
                        QPointF midPoint((p1.x() + p2.x()) / 2, (p1.y() + p2.y()) / 2);
                        path.quadTo(p1, midPoint);
                    }
                }
                painter.setPen(QPen(currentStroke.color, currentStroke.width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                painter.drawPath(path);
            }
            else if (currentStroke.toolType == DrawStroke::LINE && currentStroke.points.size() >= 2) {
                painter.setPen(QPen(currentStroke.color, currentStroke.width, Qt::DashLine, Qt::RoundCap));
                painter.drawLine(currentStroke.points[0].x, currentStroke.points[0].y,
                               currentStroke.points.back().x, currentStroke.points.back().y);
            }
            else if (currentStroke.toolType == DrawStroke::RECTANGLE && currentStroke.points.size() >= 2) {
                painter.setPen(QPen(currentStroke.color, currentStroke.width, Qt::DashLine, Qt::RoundCap));
                painter.setBrush(Qt::NoBrush);
                int x1 = currentStroke.points[0].x;
                int y1 = currentStroke.points[0].y;
                int x2 = currentStroke.points.back().x;
                int y2 = currentStroke.points.back().y;
                painter.drawRect(QRect(QPoint(x1, y1), QPoint(x2, y2)));
            }
            else if (currentStroke.toolType == DrawStroke::CIRCLE && currentStroke.points.size() >= 2) {
                painter.setPen(QPen(currentStroke.color, currentStroke.width, Qt::DashLine, Qt::RoundCap));
                painter.setBrush(Qt::NoBrush);
                int x1 = currentStroke.points[0].x;
                int y1 = currentStroke.points[0].y;
                int x2 = currentStroke.points.back().x;
                int y2 = currentStroke.points.back().y;
                painter.drawEllipse(QRect(QPoint(x1, y1), QPoint(x2, y2)));
            }
            else if (currentStroke.toolType == DrawStroke::ERASER) {
                painter.setPen(QPen(Qt::red, 2, Qt::DashLine));
                painter.setBrush(Qt::NoBrush);
                for (const auto& pt : currentStroke.points) {
                    painter.drawEllipse(QPoint(pt.x, pt.y), currentStroke.width * 2, currentStroke.width * 2);
                }
            }
        }

        painter.setPen(darkTheme ? Qt::white : Qt::black);
        painter.drawText(10, 20, "Mouse: Drag=Rotate | Scroll=Zoom");
        painter.drawText(10, 40, "Keys: WASD=Move | Arrows=Rotate | R=Reset | Tab=Select Shape");
        painter.drawText(10, 60, QString("Shapes: %1 | Ctrl+C=Clear | Ctrl+Shift+C=Clear All").arg(shapes.size()));

        if (selectedShapeIndex >= 0 && selectedShapeIndex < static_cast<int>(shapes.size())) {
            painter.setPen(QColor(255, 165, 0));
            painter.setFont(QFont("Arial", 11, QFont::Bold));
            painter.drawText(10, 85, QString("SELECTED SHAPE #%1 | Move: I/J/K/L/U/O").arg(selectedShapeIndex + 1));
        }

        if (drawingMode) {
            painter.setPen(Qt::green);
            painter.setFont(QFont("Arial", 11, QFont::Bold));
            int yOffset = (selectedShapeIndex >= 0) ? 105 : 85;
            painter.drawText(10, yOffset, QString("✏️ DRAWING MODE: %1 | Ctrl+D to exit").arg(getCurrentToolName()));
        }
    }

    void mousePressEvent(QMouseEvent* e) override {
        lastMousePos = e->pos();
        
        if (drawingMode && e->button() == Qt::LeftButton) {
            isDrawing = true;
            currentStroke.points.clear();
            currentStroke.color = drawColor;
            currentStroke.width = drawWidth;
            currentStroke.toolType = currentTool;
            drawStartPoint = Point2D(e->pos().x(), e->pos().y());
            currentStroke.points.push_back(drawStartPoint);
        }
    }

    void mouseMoveEvent(QMouseEvent* e) override {
        if (drawingMode && isDrawing && (e->buttons() & Qt::LeftButton)) {
            if (currentTool == DrawStroke::PEN || currentTool == DrawStroke::ERASER) {
                currentStroke.points.push_back(Point2D(e->pos().x(), e->pos().y()));
            } else {
                if (currentStroke.points.size() > 1) {
                    currentStroke.points.pop_back();
                }
                currentStroke.points.push_back(Point2D(e->pos().x(), e->pos().y()));
            }
            update();
        } else if (!drawingMode && (e->buttons() & Qt::LeftButton)) {
            QPoint delta = e->pos() - lastMousePos;
            rotationY += delta.x() * 0.5;
            rotationX += delta.y() * 0.5;
            lastMousePos = e->pos();
            update();
        }
    }
    
    void mouseReleaseEvent(QMouseEvent* e) override {
        if (drawingMode && e->button() == Qt::LeftButton && isDrawing) {
            isDrawing = false;
            
            if (currentStroke.toolType == DrawStroke::ERASER) {
                if (currentStroke.points.size() >= 1) {
                    undoStack.push_back(drawnStrokes);
                    redoStack.clear();
                    
                    int eraserRadius = currentStroke.width * 2;
                    std::vector<DrawStroke> remainingStrokes;
                    
                    for (const auto& stroke : drawnStrokes) {
                        bool shouldDelete = false;
                        
                        for (const auto& strokePt : stroke.points) {
                            for (const auto& eraserPt : currentStroke.points) {
                                int dx = strokePt.x - eraserPt.x;
                                int dy = strokePt.y - eraserPt.y;
                                double dist = sqrt(dx*dx + dy*dy);
                                
                                if (dist < eraserRadius) {
                                    shouldDelete = true;
                                    break;
                                }
                            }
                            if (shouldDelete) break;
                        }
                        
                        if (!shouldDelete) {
                            remainingStrokes.push_back(stroke);
                        }
                    }
                    
                    drawnStrokes = remainingStrokes;
                }
            } else {
                if (currentStroke.points.size() >= 1) {
                    undoStack.push_back(drawnStrokes);
                    redoStack.clear();
                    drawnStrokes.push_back(currentStroke);
                }
            }
            
            currentStroke.points.clear();
            update();
        }
    }

    void wheelEvent(QWheelEvent* e) override {
        zoom *= (e->angleDelta().y() > 0) ? 1.1 : 0.9;
        zoom = std::clamp(zoom, 0.1, 100.0);  // Increased max zoom from 15 to 100
        update();
    }

    void keyPressEvent(QKeyEvent* e) override {
        // Shape selection controls
        if (e->key() == Qt::Key_Tab) {
            if (e->modifiers() & Qt::ShiftModifier) {
                selectPrevShape();
            } else {
                selectNextShape();
            }
            return;
        }

        // Shape movement controls (only if a shape is selected)
        if (selectedShapeIndex >= 0) {
            const double moveStep = 0.5;
            switch (e->key()) {
                case Qt::Key_I: moveSelectedShape(0, moveStep, 0); return;     // Move up
                case Qt::Key_K: moveSelectedShape(0, -moveStep, 0); return;    // Move down
                case Qt::Key_J: moveSelectedShape(-moveStep, 0, 0); return;    // Move left
                case Qt::Key_L: moveSelectedShape(moveStep, 0, 0); return;     // Move right
                case Qt::Key_U: moveSelectedShape(0, 0, moveStep); return;     // Move forward (Z+)
                case Qt::Key_O: moveSelectedShape(0, 0, -moveStep); return;    // Move backward (Z-)
            }
        }

        // Original camera/view controls
        switch (e->key()) {
            case Qt::Key_W: cameraY += 0.5; break;
            case Qt::Key_S: cameraY -= 0.5; break;
            case Qt::Key_A: cameraX -= 0.5; break;
            case Qt::Key_D:
                if (e->modifiers() == Qt::NoModifier) {
                    cameraX += 0.5;
                }
                break;
            case Qt::Key_Up: rotationX -= 5; break;
            case Qt::Key_Down: rotationX += 5; break;
            case Qt::Key_Left: rotationY -= 5; break;
            case Qt::Key_Right: rotationY += 5; break;
            case Qt::Key_R:
                rotationX = 30; rotationY = 45; zoom = 3.5;
                cameraX = cameraY = 0; cameraZ = 5;
                break;
            case Qt::Key_Space:
                if (!e->isAutoRepeat()) {
                    emit spacePressed();
                }
                return;
        }
        update();
    }

    void keyReleaseEvent(QKeyEvent* e) override {
        if (e->key() == Qt::Key_Space && !e->isAutoRepeat()) {
            emit spaceReleased();
        }
    }

signals:
    void spacePressed();
    void spaceReleased();

public:
    Renderer(QWidget* parent = nullptr) : QWidget(parent) {
        setFocusPolicy(Qt::StrongFocus);
        setMinimumSize(800, 600);
    }

    void addCube(double size = 2.5) {
        Shape cube;
        for (int i = 0; i < 8; i++) {
            cube.vertices.push_back(Point3D(
                (i & 1) ? size : -size,
                (i & 2) ? size : -size,
                (i & 4) ? size : -size
            ));
        }
        int edges[][2] = {{0,1},{1,3},{3,2},{2,0},{4,5},{5,7},{7,6},{6,4},{0,4},{1,5},{2,6},{3,7}};
        for (auto& e : edges) cube.edges.push_back(Edge(e[0], e[1]));
        
        cube.faces.push_back(Face{0, 1, 3, 2});
        cube.faces.push_back(Face{4, 6, 7, 5});
        cube.faces.push_back(Face{0, 4, 5, 1});
        cube.faces.push_back(Face{2, 3, 7, 6});
        cube.faces.push_back(Face{0, 2, 6, 4});
        cube.faces.push_back(Face{1, 5, 7, 3});
        
        shapes.push_back(cube);
        update();
    }

    void addPyramid(double base = 2.5, double height = 4.0) {
        Shape pyramid;
        pyramid.vertices = {
            {-base, -1, -base}, {base, -1, -base}, {base, -1, base}, {-base, -1, base}, {0, height, 0}
        };
        int edges[][2] = {{0,1},{1,2},{2,3},{3,0},{0,4},{1,4},{2,4},{3,4}};
        for (auto& e : edges) pyramid.edges.push_back(Edge(e[0], e[1]));
        
        pyramid.faces.push_back(Face({0, 1, 2, 3}));
        pyramid.faces.push_back(Face({1, 4, 0}));
        pyramid.faces.push_back(Face({2, 4, 1}));
        pyramid.faces.push_back(Face({3, 4, 2}));
        pyramid.faces.push_back(Face({0, 4, 3}));
        
        shapes.push_back(pyramid);
        update();
    }

    void addSphere(int latSegments = 30, int lonSegments = 48, double radius = 2.5) {
        Shape sphere;
        sphere.type = Shape::SPHERE;

        // Top pole vertex
        sphere.vertices.push_back(Point3D(0, radius, 0));

        // Generate vertices for latitude circles
        for (int lat = 1; lat < latSegments; lat++) {
            double theta = M_PI * lat / latSegments;
            double sinTheta = sin(theta);
            double cosTheta = cos(theta);

            for (int lon = 0; lon < lonSegments; lon++) {
                double phi = 2 * M_PI * lon / lonSegments;
                double x = radius * sinTheta * cos(phi);
                double y = radius * cosTheta;
                double z = radius * sinTheta * sin(phi);
                sphere.vertices.push_back(Point3D(x, y, z));
            }
        }

        // Bottom pole vertex
        sphere.vertices.push_back(Point3D(0, -radius, 0));

        // Create edges and faces
        // Top cap triangles
        for (int lon = 0; lon < lonSegments; lon++) {
            int next = (lon + 1) % lonSegments;
            sphere.edges.push_back(Edge(0, 1 + lon));
            sphere.edges.push_back(Edge(1 + lon, 1 + next));
            sphere.faces.push_back(Face{0, 1 + lon, 1 + next});
        }

        // Middle quads (as two triangles each)
        for (int lat = 0; lat < latSegments - 2; lat++) {
            for (int lon = 0; lon < lonSegments; lon++) {
                int next = (lon + 1) % lonSegments;
                int current = 1 + lat * lonSegments + lon;
                int currentNext = 1 + lat * lonSegments + next;
                int below = 1 + (lat + 1) * lonSegments + lon;
                int belowNext = 1 + (lat + 1) * lonSegments + next;

                sphere.edges.push_back(Edge(current, currentNext));
                sphere.edges.push_back(Edge(current, below));

                // Two triangles for each quad
                sphere.faces.push_back(Face{current, below, belowNext});
                sphere.faces.push_back(Face{current, belowNext, currentNext});
            }
        }

        // Bottom cap triangles
        int bottomPole = sphere.vertices.size() - 1;
        int lastRing = 1 + (latSegments - 2) * lonSegments;
        for (int lon = 0; lon < lonSegments; lon++) {
            int next = (lon + 1) % lonSegments;
            sphere.edges.push_back(Edge(lastRing + lon, bottomPole));
            sphere.edges.push_back(Edge(lastRing + lon, lastRing + next));
            // Fixed winding order for bottom cap
            sphere.faces.push_back(Face{lastRing + lon, bottomPole, lastRing + next});
        }

        shapes.push_back(sphere);
        update();
    }

    void selectShape(int index) {
        if (index >= -1 && index < static_cast<int>(shapes.size())) {
            selectedShapeIndex = index;
            update();
        }
    }

    void selectNextShape() {
        if (shapes.empty()) {
            selectedShapeIndex = -1;
        } else if (selectedShapeIndex < static_cast<int>(shapes.size()) - 1) {
            selectedShapeIndex++;
        } else {
            selectedShapeIndex = 0;
        }
        update();
    }

    void selectPrevShape() {
        if (shapes.empty()) {
            selectedShapeIndex = -1;
        } else if (selectedShapeIndex <= 0) {
            selectedShapeIndex = shapes.size() - 1;
        } else {
            selectedShapeIndex--;
        }
        update();
    }

    void moveSelectedShape(double dx, double dy, double dz) {
        if (selectedShapeIndex >= 0 && selectedShapeIndex < static_cast<int>(shapes.size())) {
            Shape& shape = shapes[selectedShapeIndex];
            for (auto& vertex : shape.vertices) {
                vertex.x += dx;
                vertex.y += dy;
                vertex.z += dz;
            }
            update();
        }
    }

    void moveShape(int index, double dx, double dy, double dz) {
        if (index >= 0 && index < static_cast<int>(shapes.size())) {
            Shape& shape = shapes[index];
            for (auto& vertex : shape.vertices) {
                vertex.x += dx;
                vertex.y += dy;
                vertex.z += dz;
            }
            update();
        }
    }

    void deleteSelectedShape() {
        if (selectedShapeIndex >= 0 && selectedShapeIndex < static_cast<int>(shapes.size())) {
            shapes.erase(shapes.begin() + selectedShapeIndex);
            if (shapes.empty()) {
                selectedShapeIndex = -1;
            } else if (selectedShapeIndex >= static_cast<int>(shapes.size())) {
                selectedShapeIndex = shapes.size() - 1;
            }
            update();
        }
    }

    void deleteShape(int index) {
        if (index >= 0 && index < static_cast<int>(shapes.size())) {
            shapes.erase(shapes.begin() + index);
            if (selectedShapeIndex == index) {
                selectedShapeIndex = -1;
            } else if (selectedShapeIndex > index) {
                selectedShapeIndex--;
            }
            update();
        }
    }

    void scaleShape(int index, double sx, double sy, double sz) {
        if (index >= 0 && index < static_cast<int>(shapes.size())) {
            Shape& shape = shapes[index];
            // Calculate centroid
            double cx = 0, cy = 0, cz = 0;
            for (const auto& v : shape.vertices) {
                cx += v.x; cy += v.y; cz += v.z;
            }
            cx /= shape.vertices.size();
            cy /= shape.vertices.size();
            cz /= shape.vertices.size();
            // Scale relative to centroid
            for (auto& v : shape.vertices) {
                v.x = cx + (v.x - cx) * sx;
                v.y = cy + (v.y - cy) * sy;
                v.z = cz + (v.z - cz) * sz;
            }
            update();
        }
    }

    void scaleSelectedShape(double sx, double sy, double sz) {
        scaleShape(selectedShapeIndex, sx, sy, sz);
    }

    void setShapePosition(int index, double x, double y, double z) {
        if (index >= 0 && index < static_cast<int>(shapes.size())) {
            Shape& shape = shapes[index];
            // Calculate current centroid
            double cx = 0, cy = 0, cz = 0;
            for (const auto& v : shape.vertices) {
                cx += v.x; cy += v.y; cz += v.z;
            }
            cx /= shape.vertices.size();
            cy /= shape.vertices.size();
            cz /= shape.vertices.size();
            // Translate to target position
            double dx = x - cx, dy = y - cy, dz = z - cz;
            for (auto& v : shape.vertices) {
                v.x += dx; v.y += dy; v.z += dz;
            }
            update();
        }
    }

    void setSelectedPosition(double x, double y, double z) {
        setShapePosition(selectedShapeIndex, x, y, z);
    }

    void duplicateShape(int index) {
        if (index >= 0 && index < static_cast<int>(shapes.size())) {
            Shape copy = shapes[index];
            // Offset the copy slightly so it's visible
            for (auto& v : copy.vertices) {
                v.x += 1.0;
                v.z += 1.0;
            }
            shapes.push_back(copy);
            selectedShapeIndex = shapes.size() - 1;
            update();
        }
    }

    void duplicateSelectedShape() {
        duplicateShape(selectedShapeIndex);
    }

    void resetView() {
        rotationX = 30; rotationY = 45;
        zoom = 3.5;
        cameraX = 0; cameraY = 0; cameraZ = 5;
        update();
    }

    double getRotationX() const { return rotationX; }
    double getRotationY() const { return rotationY; }
    double getZoom() const { return zoom; }
    double getCameraX() const { return cameraX; }
    double getCameraY() const { return cameraY; }
    double getCameraZ() const { return cameraZ; }
    bool isDarkTheme() const { return darkTheme; }
    bool isGridEnabled() const { return gridEnabled; }

    int getSelectedShapeIndex() const {
        return selectedShapeIndex;
    }

    int getShapeCount() const {
        return shapes.size();
    }

    QString getSceneDescription() const {
        QString desc;

        // --- SHAPES ---
        desc += QString("SHAPES: %1 total\n").arg(shapes.size());

        if (shapes.empty()) {
            desc += "  (none)\n";
        } else {
            for (size_t i = 0; i < shapes.size(); i++) {
                const Shape& shape = shapes[i];

                QString shapeType;
                double approxSize = 0;
                if (shape.type == Shape::SPHERE) {
                    shapeType = "Sphere";
                    // Estimate radius from first vertex distance to center
                    if (shape.vertices.size() > 1) {
                        approxSize = std::sqrt(shape.vertices[0].x * shape.vertices[0].x +
                                               shape.vertices[0].y * shape.vertices[0].y +
                                               shape.vertices[0].z * shape.vertices[0].z);
                    }
                } else if (shape.vertices.size() == 8 && shape.edges.size() == 12) {
                    shapeType = "Cube";
                    approxSize = std::abs(shape.vertices[0].x - shape.vertices[1].x);
                } else if (shape.vertices.size() == 5) {
                    shapeType = "Pyramid";
                    approxSize = std::abs(shape.vertices[0].x - shape.vertices[1].x);
                } else {
                    shapeType = QString("Polyhedron(%1v/%2e/%3f)")
                        .arg(shape.vertices.size())
                        .arg(shape.edges.size())
                        .arg(shape.faces.size());
                }

                double cx = 0, cy = 0, cz = 0;
                for (const auto& v : shape.vertices) {
                    cx += v.x; cy += v.y; cz += v.z;
                }
                cx /= shape.vertices.size();
                cy /= shape.vertices.size();
                cz /= shape.vertices.size();

                QString sel = (static_cast<int>(i) == selectedShapeIndex) ? " [SELECTED]" : "";
                desc += QString("  [%1] %2 pos=(%3,%4,%5) size~%6%7\n")
                    .arg(i).arg(shapeType)
                    .arg(cx, 0, 'f', 1).arg(cy, 0, 'f', 1).arg(cz, 0, 'f', 1)
                    .arg(approxSize, 0, 'f', 1).arg(sel);
            }
        }

        // --- SELECTION ---
        if (selectedShapeIndex >= 0) {
            desc += QString("SELECTED: Shape %1\n").arg(selectedShapeIndex);
        } else {
            desc += "SELECTED: none\n";
        }

        // --- CAMERA & VIEW ---
        desc += QString("CAMERA: rotation=(%1,%2) zoom=%3 position=(%4,%5,%6)\n")
            .arg(rotationX, 0, 'f', 1).arg(rotationY, 0, 'f', 1).arg(zoom, 0, 'f', 1)
            .arg(cameraX, 0, 'f', 1).arg(cameraY, 0, 'f', 1).arg(cameraZ, 0, 'f', 1);

        // --- DISPLAY STATE ---
        desc += QString("THEME: %1\n").arg(darkTheme ? "dark" : "light");
        desc += QString("GRID: %1\n").arg(gridEnabled ? "on" : "off");
        desc += QString("DRAWING_MODE: %1\n").arg(drawingMode ? "on" : "off");
        desc += QString("DRAWINGS: %1 stroke(s)\n").arg(drawnStrokes.size());

        // --- CROSS SECTION ---
        desc += QString("CROSS_SECTION: %1\n").arg(crossSectionEnabled ? "on" : "off");
        if (crossSectionEnabled) {
            desc += QString("  plane_pos=(%1,%2,%3) plane_rot=(%4,%5)\n")
                .arg(planeX, 0, 'f', 1).arg(planeY, 0, 'f', 1).arg(planeZ, 0, 'f', 1)
                .arg(planeAngleX, 0, 'f', 1).arg(planeAngleY, 0, 'f', 1);
        }

        return desc;
    }

    void toggleCrossSection() {
        crossSectionEnabled = !crossSectionEnabled;
        update();
    }

    void clearShapes() {
        shapes.clear();
        selectedShapeIndex = -1;
        update();
    }

    void toggleTheme() {
        darkTheme = !darkTheme;
        if (darkTheme) {
            bgColor = QColor(30, 30, 30);
            gridColor = QColor(80, 80, 80);
            edgeColor = QColor(200, 200, 200);
            backEdgeColor = QColor(100, 100, 100);
        } else {
            bgColor = Qt::white;
            gridColor = QColor(100, 100, 100);
            edgeColor = Qt::black;
            backEdgeColor = QColor(150, 150, 150);
        }
        update();
    }

    void setTheme(bool dark) {
        if (darkTheme != dark) toggleTheme();
    }

    void toggleGrid() {
        gridEnabled = !gridEnabled;
        update();
    }

    void setGrid(bool enabled) {
        gridEnabled = enabled;
        update();
    }

    void setRotation(double x, double y) {
        rotationX = x;
        rotationY = y;
        update();
    }

    void setZoom(double z) {
        zoom = z;
        update();
    }

    void setCamera(double x, double y, double z) {
        cameraX = x;
        cameraY = y;
        cameraZ = z;
        update();
    }

    void setPlanePosition(double x, double y, double z) {
        planeX = x;
        planeY = y;
        planeZ = z;
        update();
    }

    void setPlaneRotation(double x, double y) {
        planeAngleX = x;
        planeAngleY = y;
        update();
    }
    
    void toggleDrawingMode() {
        drawingMode = !drawingMode;
        if (!drawingMode) {
            isDrawing = false;
            currentStroke.points.clear();
        }
        update();
    }
    
    void clearDrawings() {
        if (!drawnStrokes.empty()) {
            undoStack.push_back(drawnStrokes);
            redoStack.clear();
        }
        drawnStrokes.clear();
        currentStroke.points.clear();
        isDrawing = false;
        update();
    }
    
    void clearScreen() {
        if (!shapes.empty() || !drawnStrokes.empty()) {
            undoStack.push_back(drawnStrokes);
            redoStack.clear();
        }
        shapes.clear();
        selectedShapeIndex = -1;
        drawnStrokes.clear();
        currentStroke.points.clear();
        isDrawing = false;
        update();
    }
    
    void undo() {
        if (!undoStack.empty()) {
            redoStack.push_back(drawnStrokes);
            drawnStrokes = undoStack.back();
            undoStack.pop_back();
            update();
        }
    }
    
    void redo() {
        if (!redoStack.empty()) {
            undoStack.push_back(drawnStrokes);
            drawnStrokes = redoStack.back();
            redoStack.pop_back();
            update();
        }
    }
    
    void undoLastStroke() {
        if (!drawnStrokes.empty()) {
            undoStack.push_back(drawnStrokes);
            redoStack.clear();
            drawnStrokes.pop_back();
            update();
        }
    }
    
    void setDrawColor(const QColor& color) {
        drawColor = color;
    }
    
    void setDrawWidth(int width) {
        drawWidth = std::clamp(width, 1, 20);
    }
    
    void setDrawTool(DrawStroke::Type tool) {
        currentTool = tool;
        update();
    }
    
    QString getCurrentToolName() const {
        switch(currentTool) {
            case DrawStroke::PEN: return "Pen";
            case DrawStroke::LINE: return "Line";
            case DrawStroke::RECTANGLE: return "Rectangle";
            case DrawStroke::CIRCLE: return "Circle";
            case DrawStroke::ERASER: return "Eraser";
            default: return "Pen";
        }
    }

    void saveState(QSettings& settings) {
        settings.setValue("renderer/rotationX", rotationX);
        settings.setValue("renderer/rotationY", rotationY);
        settings.setValue("renderer/zoom", zoom);
        settings.setValue("renderer/cameraX", cameraX);
        settings.setValue("renderer/cameraY", cameraY);
        settings.setValue("renderer/cameraZ", cameraZ);
        settings.setValue("renderer/darkTheme", darkTheme);
        settings.setValue("renderer/gridEnabled", gridEnabled);
        settings.setValue("renderer/crossSectionEnabled", crossSectionEnabled);
        settings.setValue("renderer/planeX", planeX);
        settings.setValue("renderer/planeY", planeY);
        settings.setValue("renderer/planeZ", planeZ);
        settings.setValue("renderer/planeAngleX", planeAngleX);
        settings.setValue("renderer/planeAngleY", planeAngleY);
        settings.setValue("renderer/drawingMode", drawingMode);
        settings.setValue("renderer/drawColor", drawColor);
        settings.setValue("renderer/drawWidth", drawWidth);
        settings.setValue("renderer/currentTool", (int)currentTool);
        
        settings.beginWriteArray("drawings");
        for (size_t i = 0; i < drawnStrokes.size(); i++) {
            settings.setArrayIndex(i);
            const DrawStroke& stroke = drawnStrokes[i];
            settings.setValue("color", stroke.color);
            settings.setValue("width", stroke.width);
            settings.setValue("toolType", (int)stroke.toolType);
            
            QVariantList points;
            for (const auto& pt : stroke.points) {
                points.append(pt.x);
                points.append(pt.y);
            }
            settings.setValue("points", points);
        }
        settings.endArray();
        
        settings.beginWriteArray("shapes");
        for (size_t i = 0; i < shapes.size(); i++) {
            settings.setArrayIndex(i);
            const Shape& shape = shapes[i];
            
            settings.beginWriteArray("vertices");
            for (size_t j = 0; j < shape.vertices.size(); j++) {
                settings.setArrayIndex(j);
                settings.setValue("x", shape.vertices[j].x);
                settings.setValue("y", shape.vertices[j].y);
                settings.setValue("z", shape.vertices[j].z);
            }
            settings.endArray();
            
            settings.beginWriteArray("edges");
            for (size_t j = 0; j < shape.edges.size(); j++) {
                settings.setArrayIndex(j);
                settings.setValue("start", shape.edges[j].start);
                settings.setValue("end", shape.edges[j].end);
            }
            settings.endArray();
            
            settings.beginWriteArray("faces");
            for (size_t j = 0; j < shape.faces.size(); j++) {
                settings.setArrayIndex(j);
                QVariantList verts;
                for (int v : shape.faces[j].vertices) {
                    verts.append(v);
                }
                settings.setValue("vertices", verts);
            }
            settings.endArray();
        }
        settings.endArray();
    }

    void loadState(QSettings& settings) {
        rotationX = settings.value("renderer/rotationX", 30.0).toDouble();
        rotationY = settings.value("renderer/rotationY", 45.0).toDouble();
        zoom = settings.value("renderer/zoom", 3.5).toDouble();
        cameraX = settings.value("renderer/cameraX", 0.0).toDouble();
        cameraY = settings.value("renderer/cameraY", 0.0).toDouble();
        cameraZ = settings.value("renderer/cameraZ", 5.0).toDouble();
        bool dark = settings.value("renderer/darkTheme", false).toBool();
        setTheme(dark);
        gridEnabled = settings.value("renderer/gridEnabled", true).toBool();
        crossSectionEnabled = settings.value("renderer/crossSectionEnabled", false).toBool();
        planeX = settings.value("renderer/planeX", 0.0).toDouble();
        planeY = settings.value("renderer/planeY", 0.0).toDouble();
        planeZ = settings.value("renderer/planeZ", 0.0).toDouble();
        planeAngleX = settings.value("renderer/planeAngleX", 0.0).toDouble();
        planeAngleY = settings.value("renderer/planeAngleY", 0.0).toDouble();
        drawingMode = settings.value("renderer/drawingMode", false).toBool();
        drawColor = settings.value("renderer/drawColor", QColor(Qt::red)).value<QColor>();
        drawWidth = settings.value("renderer/drawWidth", 3).toInt();
        currentTool = (DrawStroke::Type)settings.value("renderer/currentTool", (int)DrawStroke::PEN).toInt();
        
        drawnStrokes.clear();
        int drawingCount = settings.beginReadArray("drawings");
        for (int i = 0; i < drawingCount; i++) {
            settings.setArrayIndex(i);
            DrawStroke stroke;
            stroke.color = settings.value("color").value<QColor>();
            stroke.width = settings.value("width").toInt();
            stroke.toolType = (DrawStroke::Type)settings.value("toolType", (int)DrawStroke::PEN).toInt();
            
            QVariantList points = settings.value("points").toList();
            for (int j = 0; j < points.size(); j += 2) {
                if (j + 1 < points.size()) {
                    stroke.points.push_back(Point2D(points[j].toInt(), points[j+1].toInt()));
                }
            }
            
            if (stroke.points.size() >= 2) {
                drawnStrokes.push_back(stroke);
            }
        }
        settings.endArray();
        
        shapes.clear();
        int shapeCount = settings.beginReadArray("shapes");
        for (int i = 0; i < shapeCount; i++) {
            settings.setArrayIndex(i);
            Shape shape;
            
            int vertCount = settings.beginReadArray("vertices");
            for (int j = 0; j < vertCount; j++) {
                settings.setArrayIndex(j);
                shape.vertices.push_back(Point3D(
                    settings.value("x").toDouble(),
                    settings.value("y").toDouble(),
                    settings.value("z").toDouble()
                ));
            }
            settings.endArray();
            
            int edgeCount = settings.beginReadArray("edges");
            for (int j = 0; j < edgeCount; j++) {
                settings.setArrayIndex(j);
                shape.edges.push_back(Edge(
                    settings.value("start").toInt(),
                    settings.value("end").toInt()
                ));
            }
            settings.endArray();
            
            int faceCount = settings.beginReadArray("faces");
            for (int j = 0; j < faceCount; j++) {
                settings.setArrayIndex(j);
                QVariantList verts = settings.value("vertices").toList();
                std::vector<int> faceVerts;
                for (const QVariant& v : verts) {
                    faceVerts.push_back(v.toInt());
                }
                shape.faces.push_back(Face(faceVerts));
            }
            settings.endArray();
            
            shapes.push_back(shape);
        }
        settings.endArray();
        
        update();
    }
};

class MainWindow : public QMainWindow {
    Q_OBJECT

private:
    enum Language { ENGLISH, UKRAINIAN };
    Language currentLanguage = ENGLISH;

    // UI widgets
    QTextEdit* chatDisplay;
    QLineEdit* chatInput;
    QPushButton* sendButton;
    QDockWidget* crossSectionDock;
    QDockWidget* aiChatDock;
    QDockWidget* drawingToolsDock;
    QDoubleSpinBox* posXSpinBox;
    QDoubleSpinBox* posYSpinBox;
    QDoubleSpinBox* posZSpinBox;
    QDoubleSpinBox* angleXSpinBox;
    QDoubleSpinBox* angleYSpinBox;

    // Labels that need translation
    QLabel* posXLabel;
    QLabel* posYLabel;
    QLabel* posZLabel;
    QLabel* angleXLabel;
    QLabel* angleYLabel;
    QLabel* drawingLabel;
    QLabel* drawingInfoLabel;
    QLabel* colorLabelToolbar;
    QLabel* widthLabelToolbar;

    // Menus and actions
    QMenu* shapeMenu;
    QMenu* viewMenu;
    QMenu* settingsMenu;
    QAction* addCubeAction;
    QAction* addPyramidAction;
    QAction* addSphereAction;
    QAction* selectNextAction;
    QAction* selectPrevAction;
    QAction* clearShapesAction;
    QAction* clearScreenAction;
    QAction* crossAction;
    QAction* aiAction;
    QAction* drawDockAction;
    QAction* drawModeAction;
    QAction* undoAction;
    QAction* redoAction;
    QAction* clearDrawAction;
    QAction* gridAction;
    QAction* themeAction;
    QAction* setApiKeyAction;
    QAction* languageAction;

    // Toolbar actions
    QAction* penAction;
    QAction* lineAction;
    QAction* rectAction;
    QAction* circleAction;
    QAction* eraserAction;
    QAction* undoToolbarAction;
    QAction* redoToolbarAction;
    QToolBar* bottomToolbar;

    Renderer* renderer;
    QNetworkAccessManager* networkManager;
    QString apiKey;

    void loadApiKeys() {
        QSettings settings("GeometryViz", "AI");
        apiKey = settings.value("openrouter_api_key", "").toString();

        // Don't prompt on startup
        // User can set API key later via Settings menu if they want AI chat
    }

    void loadLanguageSettings() {
        QSettings settings("GeometryViz", "UI");
        int lang = settings.value("language", ENGLISH).toInt();
        currentLanguage = static_cast<Language>(lang);
    }

    void saveLanguageSettings() {
        QSettings settings("GeometryViz", "UI");
        settings.setValue("language", static_cast<int>(currentLanguage));
    }

    QString translate(const QString& key) {
        static QMap<QString, QMap<Language, QString>> translations = {
            // Window and Docks
            {"window_title", {{ENGLISH, "3D Geometry Visualizer"}, {UKRAINIAN, "3D Візуалізатор Геометрії"}}},
            {"ai_chat", {{ENGLISH, "AI Chat"}, {UKRAINIAN, "AI Чат"}}},
            {"cross_section", {{ENGLISH, "Cross-Section Settings"}, {UKRAINIAN, "Налаштування Перерізу"}}},
            {"drawing_tools", {{ENGLISH, "Drawing Tools"}, {UKRAINIAN, "Інструменти Малювання"}}},

            // Cross-section labels
            {"position_x", {{ENGLISH, "Position X:"}, {UKRAINIAN, "Позиція X:"}}},
            {"position_y", {{ENGLISH, "Position Y:"}, {UKRAINIAN, "Позиція Y:"}}},
            {"position_z", {{ENGLISH, "Position Z:"}, {UKRAINIAN, "Позиція Z:"}}},
            {"angle_x", {{ENGLISH, "Angle X:"}, {UKRAINIAN, "Кут X:"}}},
            {"angle_y", {{ENGLISH, "Angle Y:"}, {UKRAINIAN, "Кут Y:"}}},

            // Chat
            {"chat_placeholder", {{ENGLISH, "Type your command or question..."}, {UKRAINIAN, "Введіть команду або запитання..."}}},
            {"send", {{ENGLISH, "Send"}, {UKRAINIAN, "Надіслати"}}},

            // Drawing panel
            {"drawing_panel", {{ENGLISH, "<b>Drawing Tools Panel</b>"}, {UKRAINIAN, "<b>Панель Інструментів Малювання</b>"}}},
            {"drawing_info", {{ENGLISH, "Use the bottom toolbar for drawing controls"}, {UKRAINIAN, "Використовуйте нижню панель для керування малюванням"}}},

            // Toolbar
            {"color", {{ENGLISH, "Color:"}, {UKRAINIAN, "Колір:"}}},
            {"width", {{ENGLISH, "Width:"}, {UKRAINIAN, "Ширина:"}}},
            {"pen", {{ENGLISH, "✏️ Pen"}, {UKRAINIAN, "✏️ Олівець"}}},
            {"line", {{ENGLISH, "📏 Line"}, {UKRAINIAN, "📏 Лінія"}}},
            {"rectangle", {{ENGLISH, "⬜ Rectangle"}, {UKRAINIAN, "⬜ Прямокутник"}}},
            {"circle", {{ENGLISH, "⭕ Circle"}, {UKRAINIAN, "⭕ Коло"}}},
            {"eraser", {{ENGLISH, "🧹 Eraser"}, {UKRAINIAN, "🧹 Гумка"}}},
            {"undo", {{ENGLISH, "↶ Undo"}, {UKRAINIAN, "↶ Скасувати"}}},
            {"redo", {{ENGLISH, "↷ Redo"}, {UKRAINIAN, "↷ Повторити"}}},

            // Tooltips
            {"freehand_drawing", {{ENGLISH, "Freehand drawing (1)"}, {UKRAINIAN, "Малювання від руки (1)"}}},
            {"draw_line", {{ENGLISH, "Draw straight line (2)"}, {UKRAINIAN, "Намалювати пряму лінію (2)"}}},
            {"draw_rectangle", {{ENGLISH, "Draw rectangle (3)"}, {UKRAINIAN, "Намалювати прямокутник (3)"}}},
            {"draw_circle", {{ENGLISH, "Draw circle/ellipse (4)"}, {UKRAINIAN, "Намалювати коло/еліпс (4)"}}},
            {"eraser_tool", {{ENGLISH, "Erase drawings (5)"}, {UKRAINIAN, "Стерти малюнки (5)"}}},
            {"undo_tooltip", {{ENGLISH, "Undo (Ctrl+Z)"}, {UKRAINIAN, "Скасувати (Ctrl+Z)"}}},
            {"redo_tooltip", {{ENGLISH, "Redo (Ctrl+Y)"}, {UKRAINIAN, "Повторити (Ctrl+Y)"}}},

            // Menus
            {"menu_shapes", {{ENGLISH, "&Shapes"}, {UKRAINIAN, "&Фігури"}}},
            {"menu_view", {{ENGLISH, "&View"}, {UKRAINIAN, "&Вигляд"}}},
            {"menu_settings", {{ENGLISH, "&Settings"}, {UKRAINIAN, "&Налаштування"}}},

            // Shape menu
            {"add_cube", {{ENGLISH, "Add Cube"}, {UKRAINIAN, "Додати Куб"}}},
            {"add_pyramid", {{ENGLISH, "Add Pyramid"}, {UKRAINIAN, "Додати Піраміду"}}},
            {"add_sphere", {{ENGLISH, "Add Sphere"}, {UKRAINIAN, "Додати Сферу"}}},
            {"select_next", {{ENGLISH, "Select Next Shape"}, {UKRAINIAN, "Вибрати Наступну Фігуру"}}},
            {"select_previous", {{ENGLISH, "Select Previous Shape"}, {UKRAINIAN, "Вибрати Попередню Фігуру"}}},
            {"clear_shapes", {{ENGLISH, "Clear All Shapes"}, {UKRAINIAN, "Очистити Всі Фігури"}}},
            {"clear_screen", {{ENGLISH, "Clear Screen (Shapes + Drawings)"}, {UKRAINIAN, "Очистити Екран (Фігури + Малюнки)"}}},

            // View menu
            {"toggle_cross_section", {{ENGLISH, "Toggle Cross-Section"}, {UKRAINIAN, "Перемкнути Переріз"}}},
            {"toggle_ai_chat", {{ENGLISH, "Toggle AI Chat"}, {UKRAINIAN, "Перемкнути AI Чат"}}},
            {"toggle_drawing_tools", {{ENGLISH, "Toggle Drawing Tools"}, {UKRAINIAN, "Перемкнути Інструменти Малювання"}}},
            {"toggle_drawing_mode", {{ENGLISH, "Toggle Drawing Mode"}, {UKRAINIAN, "Перемкнути Режим Малювання"}}},
            {"clear_drawings", {{ENGLISH, "Clear Drawings"}, {UKRAINIAN, "Очистити Малюнки"}}},
            {"toggle_grid", {{ENGLISH, "Toggle Grid"}, {UKRAINIAN, "Перемкнути Сітку"}}},
            {"toggle_theme", {{ENGLISH, "Toggle Theme"}, {UKRAINIAN, "Перемкнути Тему"}}},

            // Settings menu
            {"set_api_key", {{ENGLISH, "Set OpenRouter API Key..."}, {UKRAINIAN, "Встановити API Ключ OpenRouter..."}}},
            {"language", {{ENGLISH, "Language / Мова"}, {UKRAINIAN, "Language / Мова"}}},
            {"english", {{ENGLISH, "English"}, {UKRAINIAN, "English"}}},
            {"ukrainian", {{ENGLISH, "Ukrainian"}, {UKRAINIAN, "Українська"}}},

            // Dialogs
            {"api_key_title", {{ENGLISH, "OpenRouter API Key"}, {UKRAINIAN, "API Ключ OpenRouter"}}},
            {"api_key_prompt", {{ENGLISH, "Enter OpenRouter API key for AI chat:"}, {UKRAINIAN, "Введіть API ключ OpenRouter для AI чату:"}}},
            {"success", {{ENGLISH, "Success"}, {UKRAINIAN, "Успіх"}}},
            {"api_key_updated", {{ENGLISH, "OpenRouter API key updated!"}, {UKRAINIAN, "API ключ OpenRouter оновлено!"}}},
            {"ready", {{ENGLISH, "Ready!"}, {UKRAINIAN, "Готово!"}}},

            // Color names
            {"red", {{ENGLISH, "Red"}, {UKRAINIAN, "Червоний"}}},
            {"blue", {{ENGLISH, "Blue"}, {UKRAINIAN, "Синій"}}},
            {"green", {{ENGLISH, "Green"}, {UKRAINIAN, "Зелений"}}},
            {"yellow", {{ENGLISH, "Yellow"}, {UKRAINIAN, "Жовтий"}}},
            {"magenta", {{ENGLISH, "Magenta"}, {UKRAINIAN, "Пурпурний"}}},
            {"cyan", {{ENGLISH, "Cyan"}, {UKRAINIAN, "Блакитний"}}},
            {"black", {{ENGLISH, "Black"}, {UKRAINIAN, "Чорний"}}},
            {"white", {{ENGLISH, "White"}, {UKRAINIAN, "Білий"}}}
        };

        return translations.value(key, {{ENGLISH, key}, {UKRAINIAN, key}}).value(currentLanguage, key);
    }

    void retranslateUI() {
        qDebug() << "retranslateUI called, current language:" << (currentLanguage == ENGLISH ? "English" : "Ukrainian");
        // Update window title
        setWindowTitle(translate("window_title"));
        qDebug() << "Window title set to:" << translate("window_title");

        // Update dock titles
        if (aiChatDock) aiChatDock->setWindowTitle(translate("ai_chat"));
        if (crossSectionDock) crossSectionDock->setWindowTitle(translate("cross_section"));
        if (drawingToolsDock) drawingToolsDock->setWindowTitle(translate("drawing_tools"));

        // Update labels
        if (posXLabel) posXLabel->setText(translate("position_x"));
        if (posYLabel) posYLabel->setText(translate("position_y"));
        if (posZLabel) posZLabel->setText(translate("position_z"));
        if (angleXLabel) angleXLabel->setText(translate("angle_x"));
        if (angleYLabel) angleYLabel->setText(translate("angle_y"));
        if (drawingLabel) drawingLabel->setText(translate("drawing_panel"));
        if (drawingInfoLabel) drawingInfoLabel->setText(translate("drawing_info"));
        if (colorLabelToolbar) colorLabelToolbar->setText(translate("color"));
        if (widthLabelToolbar) widthLabelToolbar->setText(translate("width"));

        // Update buttons
        if (sendButton) sendButton->setText(translate("send"));
        if (chatInput) chatInput->setPlaceholderText(translate("chat_placeholder"));

        // Update menus
        if (shapeMenu) shapeMenu->setTitle(translate("menu_shapes"));
        if (viewMenu) viewMenu->setTitle(translate("menu_view"));
        if (settingsMenu) settingsMenu->setTitle(translate("menu_settings"));

        // Update actions
        if (addCubeAction) addCubeAction->setText(translate("add_cube"));
        if (addPyramidAction) addPyramidAction->setText(translate("add_pyramid"));
        if (addSphereAction) addSphereAction->setText(translate("add_sphere"));
        if (selectNextAction) selectNextAction->setText(translate("select_next"));
        if (selectPrevAction) selectPrevAction->setText(translate("select_previous"));
        if (clearShapesAction) clearShapesAction->setText(translate("clear_shapes"));
        if (clearScreenAction) clearScreenAction->setText(translate("clear_screen"));
        if (crossAction) crossAction->setText(translate("toggle_cross_section"));
        if (aiAction) aiAction->setText(translate("toggle_ai_chat"));
        if (drawDockAction) drawDockAction->setText(translate("toggle_drawing_tools"));
        if (drawModeAction) drawModeAction->setText(translate("toggle_drawing_mode"));
        if (undoAction) undoAction->setText(translate("undo"));
        if (redoAction) redoAction->setText(translate("redo"));
        if (clearDrawAction) clearDrawAction->setText(translate("clear_drawings"));
        if (gridAction) gridAction->setText(translate("toggle_grid"));
        if (themeAction) themeAction->setText(translate("toggle_theme"));
        if (setApiKeyAction) setApiKeyAction->setText(translate("set_api_key"));

        // Update toolbar actions
        if (penAction) {
            penAction->setText(translate("pen"));
            penAction->setToolTip(translate("freehand_drawing"));
        }
        if (lineAction) {
            lineAction->setText(translate("line"));
            lineAction->setToolTip(translate("draw_line"));
        }
        if (rectAction) {
            rectAction->setText(translate("rectangle"));
            rectAction->setToolTip(translate("draw_rectangle"));
        }
        if (circleAction) {
            circleAction->setText(translate("circle"));
            circleAction->setToolTip(translate("draw_circle"));
        }
        if (eraserAction) {
            eraserAction->setText(translate("eraser"));
            eraserAction->setToolTip(translate("eraser_tool"));
        }
        if (undoToolbarAction) undoToolbarAction->setToolTip(translate("undo_tooltip"));
        if (redoToolbarAction) redoToolbarAction->setToolTip(translate("redo_tooltip"));
        if (bottomToolbar) bottomToolbar->setWindowTitle(translate("drawing_tools"));

        statusBar()->showMessage(translate("ready"), 3000);
    }

    void appendChat(const QString& sender, const QString& message) {
        QString color = (sender == "You") ? "#3399ff" :
                       (sender == "AI") ? "#00ff00" : "#ff3333";
        chatDisplay->append(QString("<b style='color:%1'>%2:</b> <span style='color:#000000;'>%3</span><br>")
            .arg(color, sender, message));
        chatDisplay->verticalScrollBar()->setValue(
            chatDisplay->verticalScrollBar()->maximum());
    }

    void appendThinking(const QString& thinking) {
        chatDisplay->append(QString("<div style='background-color:#3d2a00; border-left:4px solid #ffb300; padding:8px; margin:5px 0; font-style:italic; color:#000000;'>"
            "<b style='color:#ffb300;'>AI Thinking:</b><br>%1</div>")
            .arg(thinking));
        chatDisplay->verticalScrollBar()->setValue(
            chatDisplay->verticalScrollBar()->maximum());
    }

    void appendStep(const QString& step, int stepNumber) {
        chatDisplay->append(QString("<div style='background-color:#1a2a3a; border-left:4px solid #2196f3; padding:6px; margin:3px 0; color:#000000;'>"
            "<b style='color:#42a5f5;'>Step %1:</b> %2</div>")
            .arg(stepNumber).arg(step));
        chatDisplay->verticalScrollBar()->setValue(
            chatDisplay->verticalScrollBar()->maximum());
    }

    void sendMessage() {
        QString message = chatInput->text().trimmed();
        if (message.isEmpty() || apiKey.isEmpty()) return;

        appendChat("You", message);
        chatInput->clear();
        sendButton->setEnabled(false);

        QJsonObject requestBody;
        requestBody["model"] = "anthropic/claude-opus-4-6";

        QJsonArray messages;
        QJsonObject systemMsg;
        systemMsg["role"] = "system";

        // Build system message with scene context
        QString systemContent =
            "You are the AI controller of a 3D Geometry Visualizer desktop application.\n"
            "You can do ANYTHING the app supports by outputting commands. The user talks to you in natural language and you execute their intent.\n\n"

            "=== LANGUAGE ===\n"
            "You MUST write all user-facing text in Ukrainian. This includes:\n"
            "- <STEP> descriptions (e.g. <STEP>Додаю сферу з радіусом 2.5</STEP>)\n"
            "- Your final summary/chat message to the user\n"
            "The ONLY exception is <THINKING> blocks — you may think in English there.\n"
            "Commands themselves (ADD_CUBE, ROTATION, etc.) are always English keywords with numeric arguments.\n\n"

            "=== RESPONSE FORMAT ===\n"
            "Your response is parsed line-by-line. Each line is either:\n"
            "  - A COMMAND (uppercase keyword + arguments) that gets executed immediately\n"
            "  - A <THINKING>...</THINKING> block (shows your reasoning to the user in a special panel)\n"
            "  - A <STEP>description</STEP> tag (shows a numbered step label in the UI)\n"
            "  - Plain text (displayed as your chat message to the user)\n\n"
            "You MUST output commands on their own line, one per line. Arguments are space-separated.\n"
            "Use <THINKING> for complex requests to plan your approach. Use <STEP> before each logical action.\n"
            "After all commands, write a short natural-language summary so the user knows what you did.\n\n"

            "=== COMPLETE COMMAND REFERENCE ===\n\n"

            "--- ADDING SHAPES ---\n"
            "ADD_CUBE [size]                        Add a cube. size=half-extent (default 2.5). A size of 2.5 means the cube spans -2.5 to +2.5 on each axis.\n"
            "ADD_PYRAMID [base] [height]            Add a square-base pyramid. base=half-width (default 2.5), height=apex y (default 4.0).\n"
            "ADD_SPHERE [latSeg] [lonSeg] [radius]  Add a UV sphere. latSeg=latitude divisions (default 30), lonSeg=longitude divisions (default 48), radius (default 2.5). More segments = smoother.\n\n"

            "--- SELECTING SHAPES ---\n"
            "Shapes are indexed 0,1,2,... in the order they were added. Check SCENE STATE below for current indices.\n"
            "SELECT_SHAPE [index]                   Select shape by index (0-based). Highlights it orange.\n"
            "DESELECT                               Deselect all shapes (sets selection to -1).\n\n"

            "--- MOVING SHAPES ---\n"
            "MOVE_SHAPE [index] [dx] [dy] [dz]     Move shape #index by offset (dx,dy,dz). Positive X=right, Y=up, Z=toward camera.\n"
            "MOVE_SELECTED [dx] [dy] [dz]          Move the currently selected shape by offset. Must have a shape selected first.\n"
            "SET_POSITION [index] [x] [y] [z]      Teleport shape #index so its center is exactly at (x,y,z).\n"
            "SET_SELECTED_POS [x] [y] [z]          Teleport the selected shape to (x,y,z).\n\n"

            "--- SCALING SHAPES ---\n"
            "SCALE_SHAPE [index] [sx] [sy] [sz]    Scale shape #index by factors (sx,sy,sz) relative to its center. 1.0=no change, 2.0=double, 0.5=half.\n"
            "SCALE_SELECTED [sx] [sy] [sz]         Scale the selected shape.\n"
            "SCALE_UNIFORM [index] [factor]        Scale shape #index uniformly on all axes.\n"
            "SCALE_SELECTED_UNIFORM [factor]       Scale selected shape uniformly.\n\n"

            "--- DELETING SHAPES ---\n"
            "DELETE_SELECTED                        Delete the currently selected shape.\n"
            "DELETE_SHAPE [index]                   Delete shape by index. Indices shift down after deletion.\n"
            "CLEAR_SHAPES                           Delete ALL shapes (keeps drawings).\n"
            "CLEAR_SCREEN                           Delete ALL shapes AND all drawings. Full reset of scene content.\n\n"

            "--- DUPLICATING SHAPES ---\n"
            "DUPLICATE_SHAPE [index]                Copy shape #index. The copy appears offset by (+1,0,+1) and becomes selected.\n"
            "DUPLICATE_SELECTED                     Copy the selected shape.\n\n"

            "--- CAMERA & VIEW ---\n"
            "ROTATION [x] [y]                      Set view rotation in degrees. x=pitch (vertical tilt), y=yaw (horizontal spin). Default: 30 45. Range: any value, but -90<x<90 keeps things sane.\n"
            "ZOOM [value]                           Set zoom level. Default: 3.5. Range ~0.5 to 20. Higher=closer.\n"
            "CAMERA [x] [y] [z]                    Set camera offset. Default: 0 0 5. z controls depth (higher=further).\n"
            "RESET_VIEW                             Reset rotation, zoom, and camera to defaults (30,45 / 3.5 / 0,0,5).\n\n"

            "--- APPEARANCE ---\n"
            "THEME_DARK                             Switch to dark background.\n"
            "THEME_LIGHT                            Switch to light background.\n"
            "GRID_ON                                Show the ground grid.\n"
            "GRID_OFF                               Hide the ground grid.\n\n"

            "--- DRAWING / ANNOTATION MODE ---\n"
            "The app has a 2D drawing overlay on top of the 3D scene. When drawing mode is ON, mouse draws instead of rotating.\n"
            "DRAW_ON                                Enable drawing mode.\n"
            "DRAW_OFF                               Disable drawing mode (back to 3D rotation).\n"
            "CLEAR_DRAWINGS                         Erase all drawn strokes (keeps shapes).\n\n"

            "--- CROSS-SECTION (CUTTING PLANE) ---\n"
            "A flat plane that slices through shapes to show their interior cross-section.\n"
            "CROSS_ON                               Enable the cutting plane visualization.\n"
            "CROSS_OFF                              Disable it.\n"
            "PLANE_POS [x] [y] [z]                 Set cutting plane position.\n"
            "PLANE_ROT [x] [y]                     Set cutting plane rotation. x=tilt(-90 to 90), y=spin(0 to 360).\n\n"

            "=== COORDINATE SYSTEM ===\n"
            "Right-handed: +X is right, +Y is up, +Z is toward the viewer.\n"
            "Shapes spawn at the origin (0,0,0) by default.\n"
            "The grid sits at Y=-2.\n"
            "Typical visible range is roughly -10 to +10 on each axis at default zoom.\n\n"

            "=== TIPS FOR BUILDING SCENES ===\n"
            "- To place shapes side by side: add them, then SET_POSITION each one where you want it.\n"
            "- To build a snowman: add 3 spheres of decreasing size, position them stacked vertically.\n"
            "- To compare shapes: place them in a row with ~5 unit spacing.\n"
            "- For a nice view angle: ROTATION 25 -30 gives a gentle isometric look.\n"
            "- To make something bigger/smaller after adding it: SCALE_SHAPE or SCALE_UNIFORM.\n"
            "- When doing complex multi-step scenes, clear first: CLEAR_SHAPES, then build from scratch.\n"
            "- After deleting a shape, indices of later shapes shift down by 1. Re-check scene state if needed.\n\n"

            "=== EXAMPLE RESPONSES ===\n\n"
            "User: \"зроби сніговика\"\n"
            "<THINKING>\n"
            "A snowman is 3 stacked spheres of decreasing size. I need to:\n"
            "1. Clear existing shapes\n"
            "2. Add 3 spheres with different radii\n"
            "3. Position them stacked vertically\n"
            "4. Set a nice viewing angle\n"
            "</THINKING>\n"
            "<STEP>Очищаю сцену</STEP>\n"
            "CLEAR_SHAPES\n"
            "<STEP>Додаю нижню сферу (велику)</STEP>\n"
            "ADD_SPHERE 20 32 3.0\n"
            "SET_POSITION 0 0 -1 0\n"
            "<STEP>Додаю середню сферу</STEP>\n"
            "ADD_SPHERE 20 32 2.2\n"
            "SET_POSITION 1 0 3.5 0\n"
            "<STEP>Додаю голову (маленьку сферу)</STEP>\n"
            "ADD_SPHERE 16 24 1.5\n"
            "SET_POSITION 2 0 6.8 0\n"
            "<STEP>Налаштовую вид</STEP>\n"
            "ROTATION 15 -25\n"
            "ZOOM 2.5\n"
            "Ось твій сніговик! Три сфери — від великої до маленької — складені одна на одну.\n\n"

            "User: \"впиши сферу в куб\"\n"
            "<THINKING>\n"
            "An inscribed sphere touches each face of the cube at its center.\n"
            "If the cube has half-extent 2.5 (edge=5), the inscribed sphere radius = 2.5.\n"
            "Both centered at origin.\n"
            "</THINKING>\n"
            "<STEP>Додаю куб</STEP>\n"
            "ADD_CUBE 2.5\n"
            "<STEP>Додаю сферу, вписану в куб</STEP>\n"
            "ADD_SPHERE 30 48 2.5\n"
            "<STEP>Налаштовую вид для наглядності</STEP>\n"
            "ROTATION 25 -35\n"
            "Готово! Сфера з радіусом **2.5** вписана в куб з ребром **5.0** — вона торкається кожної грані куба рівно в центрі. Обидва об'єкти розташовані в початку координат.\n\n"

            "User: \"видали другу фігуру і зсунь першу вправо\"\n"
            "<STEP>Видаляю фігуру 1</STEP>\n"
            "DELETE_SHAPE 1\n"
            "<STEP>Зсуваю фігуру 0 вправо</STEP>\n"
            "MOVE_SHAPE 0 5 0 0\n"
            "Готово! Видалив другу фігуру і зсунув першу на 5 одиниць вправо.\n\n"

            "User: \"зроби темну тему і наблизь\"\n"
            "THEME_DARK\n"
            "ZOOM 6.0\n"
            "Увімкнув темну тему та наблизив камеру!\n";

        // Add current scene state to help AI understand context
        systemContent += "\n\n--- CURRENT SCENE STATE ---\n";
        systemContent += renderer->getSceneDescription();

        systemMsg["content"] = systemContent;
        messages.append(systemMsg);
        
        QJsonObject userMsg;
        userMsg["role"] = "user";
        userMsg["content"] = message;
        messages.append(userMsg);
        requestBody["messages"] = messages;

        QNetworkRequest request(QUrl("https://openrouter.ai/api/v1/chat/completions"));
        request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        request.setRawHeader("Authorization", QString("Bearer %1").arg(apiKey).toUtf8());

        QNetworkReply* reply = networkManager->post(request,
            QJsonDocument(requestBody).toJson());
        
        connect(reply, &QNetworkReply::finished, this, [this, reply]() {
            reply->deleteLater();
            sendButton->setEnabled(true);
            
            if (reply->error() != QNetworkReply::NoError) {
                QString errorMsg = reply->errorString();
                QByteArray responseData = reply->readAll();
                if (!responseData.isEmpty()) {
                    errorMsg += "\nResponse: " + QString::fromUtf8(responseData);
                }
                appendChat("Error", errorMsg);
                return;
            }

            QByteArray responseData = reply->readAll();
            QJsonDocument doc = QJsonDocument::fromJson(responseData);
            QJsonObject obj = doc.object();
            
            if (obj.contains("error")) {
                QString errorMsg = obj["error"].toObject()["message"].toString();
                appendChat("Error", "API Error: " + errorMsg);
                return;
            }
            
            if (obj.contains("choices")) {
                QString response = obj["choices"].toArray()[0].toObject()
                    ["message"].toObject()["content"].toString();
                QString userMessage = processAIResponse(response);
                appendChat("AI", userMessage);
            } else {
                appendChat("Error", "Unexpected response format");
            }
        });
    }

    QString processAIResponse(const QString& response) {
        QString processedResponse = response;
        QString userMessage;

        // Extract and display THINKING section
        int thinkStart = processedResponse.indexOf("<THINKING>");
        int thinkEnd = processedResponse.indexOf("</THINKING>");
        if (thinkStart != -1 && thinkEnd != -1) {
            QString thinking = processedResponse.mid(thinkStart + 10, thinkEnd - thinkStart - 10).trimmed();
            if (!thinking.isEmpty()) {
                appendThinking(thinking);
            }
            processedResponse.remove(thinkStart, thinkEnd - thinkStart + 11);
        }

        // Process STEP tags and commands
        QStringList lines = processedResponse.split('\n', Qt::SkipEmptyParts);
        int stepNumber = 0;

        for (const QString& line : lines) {
            QString cmd = line.trimmed();

            // Check for STEP tags
            if (cmd.startsWith("<STEP>") && cmd.endsWith("</STEP>")) {
                stepNumber++;
                QString stepText = cmd.mid(6, cmd.length() - 13);
                appendStep(stepText, stepNumber);
                continue;
            }

            QStringList parts = cmd.split(' ', Qt::SkipEmptyParts);
            if (parts.isEmpty()) continue;

            QString command = parts[0].toUpper();

            // --- Adding shapes ---
            if (command == "ADD_CUBE") {
                double size = parts.size() > 1 ? parts[1].toDouble() : 2.5;
                renderer->addCube(size);
            }
            else if (command == "ADD_SPHERE") {
                int latSegments = parts.size() > 1 ? parts[1].toInt() : 30;
                int lonSegments = parts.size() > 2 ? parts[2].toInt() : 48;
                double radius = parts.size() > 3 ? parts[3].toDouble() : 2.5;
                renderer->addSphere(latSegments, lonSegments, radius);
            }
            else if (command == "ADD_PYRAMID") {
                double base = parts.size() > 1 ? parts[1].toDouble() : 2.5;
                double height = parts.size() > 2 ? parts[2].toDouble() : 4.0;
                renderer->addPyramid(base, height);
            }
            // --- Selection ---
            else if (command == "SELECT_SHAPE" && parts.size() >= 2) {
                renderer->selectShape(parts[1].toInt());
            }
            else if (command == "DESELECT") {
                renderer->selectShape(-1);
            }
            // --- Moving ---
            else if (command == "MOVE_SHAPE" && parts.size() >= 5) {
                renderer->moveShape(parts[1].toInt(), parts[2].toDouble(), parts[3].toDouble(), parts[4].toDouble());
            }
            else if (command == "MOVE_SELECTED" && parts.size() >= 4) {
                renderer->moveSelectedShape(parts[1].toDouble(), parts[2].toDouble(), parts[3].toDouble());
            }
            else if (command == "SET_POSITION" && parts.size() >= 5) {
                renderer->setShapePosition(parts[1].toInt(), parts[2].toDouble(), parts[3].toDouble(), parts[4].toDouble());
            }
            else if (command == "SET_SELECTED_POS" && parts.size() >= 4) {
                renderer->setSelectedPosition(parts[1].toDouble(), parts[2].toDouble(), parts[3].toDouble());
            }
            // --- Scaling ---
            else if (command == "SCALE_SHAPE" && parts.size() >= 5) {
                renderer->scaleShape(parts[1].toInt(), parts[2].toDouble(), parts[3].toDouble(), parts[4].toDouble());
            }
            else if (command == "SCALE_SELECTED" && parts.size() >= 4) {
                renderer->scaleSelectedShape(parts[1].toDouble(), parts[2].toDouble(), parts[3].toDouble());
            }
            else if (command == "SCALE_UNIFORM" && parts.size() >= 3) {
                double f = parts[2].toDouble();
                renderer->scaleShape(parts[1].toInt(), f, f, f);
            }
            else if (command == "SCALE_SELECTED_UNIFORM" && parts.size() >= 2) {
                double f = parts[1].toDouble();
                renderer->scaleSelectedShape(f, f, f);
            }
            // --- Deleting ---
            else if (command == "DELETE_SELECTED") {
                renderer->deleteSelectedShape();
            }
            else if (command == "DELETE_SHAPE" && parts.size() >= 2) {
                renderer->deleteShape(parts[1].toInt());
            }
            else if (command == "CLEAR_SHAPES") {
                renderer->clearShapes();
            }
            else if (command == "CLEAR_SCREEN") {
                renderer->clearScreen();
            }
            // --- Duplicating ---
            else if (command == "DUPLICATE_SHAPE" && parts.size() >= 2) {
                renderer->duplicateShape(parts[1].toInt());
            }
            else if (command == "DUPLICATE_SELECTED") {
                renderer->duplicateSelectedShape();
            }
            // --- Camera & view ---
            else if (command == "ROTATION" && parts.size() >= 3) {
                renderer->setRotation(parts[1].toDouble(), parts[2].toDouble());
            }
            else if (command == "ZOOM" && parts.size() >= 2) {
                renderer->setZoom(parts[1].toDouble());
            }
            else if (command == "CAMERA" && parts.size() >= 4) {
                renderer->setCamera(parts[1].toDouble(), parts[2].toDouble(), parts[3].toDouble());
            }
            else if (command == "RESET_VIEW") {
                renderer->resetView();
            }
            // --- Appearance ---
            else if (command == "THEME_DARK") {
                renderer->setTheme(true);
            }
            else if (command == "THEME_LIGHT") {
                renderer->setTheme(false);
            }
            else if (command == "GRID_ON") {
                renderer->setGrid(true);
            }
            else if (command == "GRID_OFF") {
                renderer->setGrid(false);
            }
            // --- Drawing mode ---
            else if (command == "DRAW_ON") {
                renderer->drawingMode = true;
                renderer->update();
            }
            else if (command == "DRAW_OFF") {
                renderer->drawingMode = false;
                renderer->update();
            }
            else if (command == "CLEAR_DRAWINGS") {
                renderer->clearDrawings();
            }
            // --- Cross section ---
            else if (command == "CROSS_ON") {
                renderer->crossSectionEnabled = true;
                crossSectionDock->show();
                renderer->update();
            }
            else if (command == "CROSS_OFF") {
                renderer->crossSectionEnabled = false;
                crossSectionDock->hide();
                renderer->update();
            }
            else if (command == "PLANE_POS" && parts.size() >= 4) {
                double x = parts[1].toDouble();
                double y = parts[2].toDouble();
                double z = parts[3].toDouble();
                renderer->setPlanePosition(x, y, z);
                posXSpinBox->setValue(x);
                posYSpinBox->setValue(y);
                posZSpinBox->setValue(z);
            }
            else if (command == "PLANE_ROT" && parts.size() >= 3) {
                double x = parts[1].toDouble();
                double y = parts[2].toDouble();
                renderer->setPlaneRotation(x, y);
                angleXSpinBox->setValue(x);
                angleYSpinBox->setValue(y);
            }
            // --- Plain text (not a command) ---
            else {
                // Only collect lines that don't look like failed commands
                if (!cmd.isEmpty() && cmd[0].isLetter() && !cmd[0].isUpper()) {
                    userMessage += line + " ";
                } else if (!cmd.isEmpty() && cmd[0].isUpper()) {
                    // Could be start of a sentence - check if it has spaces (likely prose, not a command)
                    if (cmd.contains(' ') && !cmd.contains('_')) {
                        userMessage += line + " ";
                    }
                }
            }
        }

        return userMessage.trimmed().isEmpty() ? "Done!" : userMessage.trimmed();
    }


public:
    MainWindow() {
        // Create main central widget and layout
        QWidget* centralWidget = new QWidget(this);
        setCentralWidget(centralWidget);
        QVBoxLayout* mainLayout = new QVBoxLayout(centralWidget);
        mainLayout->setContentsMargins(0, 0, 0, 0);

        // Create renderer
        renderer = new Renderer(this);
        mainLayout->addWidget(renderer);

        // Create AI Chat Dock
        aiChatDock = new QDockWidget("AI Chat", this);
        aiChatDock->setMinimumWidth(350);
        QWidget* chatContents = new QWidget();
        QVBoxLayout* chatLayout = new QVBoxLayout(chatContents);

        chatDisplay = new QTextEdit();
        chatDisplay->setReadOnly(true);
        chatDisplay->setMinimumHeight(200);
        chatLayout->addWidget(chatDisplay);

        QHBoxLayout* inputLayout = new QHBoxLayout();
        chatInput = new QLineEdit();
        chatInput->setPlaceholderText("Type your command or question...");
        sendButton = new QPushButton("Send");

        inputLayout->addWidget(chatInput);
        inputLayout->addWidget(sendButton);
        chatLayout->addLayout(inputLayout);

        aiChatDock->setWidget(chatContents);
        addDockWidget(Qt::RightDockWidgetArea, aiChatDock);

        // Create Cross-Section Dock
        crossSectionDock = new QDockWidget("Cross-Section Settings", this);
        crossSectionDock->setMinimumWidth(350);
        QWidget* crossContents = new QWidget();
        QVBoxLayout* crossLayout = new QVBoxLayout(crossContents);

        posXLabel = new QLabel("Position X:");
        posXSpinBox = new QDoubleSpinBox();
        posXSpinBox->setRange(-100, 100);
        posXSpinBox->setSingleStep(0.1);
        posXSpinBox->setValue(0);
        crossLayout->addWidget(posXLabel);
        crossLayout->addWidget(posXSpinBox);

        posYLabel = new QLabel("Position Y:");
        posYSpinBox = new QDoubleSpinBox();
        posYSpinBox->setRange(-100, 100);
        posYSpinBox->setSingleStep(0.1);
        posYSpinBox->setValue(0);
        crossLayout->addWidget(posYLabel);
        crossLayout->addWidget(posYSpinBox);

        posZLabel = new QLabel("Position Z:");
        posZSpinBox = new QDoubleSpinBox();
        posZSpinBox->setRange(-100, 100);
        posZSpinBox->setSingleStep(0.1);
        posZSpinBox->setValue(0);
        crossLayout->addWidget(posZLabel);
        crossLayout->addWidget(posZSpinBox);

        angleXLabel = new QLabel("Angle X:");
        angleXSpinBox = new QDoubleSpinBox();
        angleXSpinBox->setRange(-90, 90);
        angleXSpinBox->setSingleStep(1);
        angleXSpinBox->setValue(0);
        crossLayout->addWidget(angleXLabel);
        crossLayout->addWidget(angleXSpinBox);

        angleYLabel = new QLabel("Angle Y:");
        angleYSpinBox = new QDoubleSpinBox();
        angleYSpinBox->setRange(0, 360);
        angleYSpinBox->setSingleStep(1);
        angleYSpinBox->setValue(0);
        crossLayout->addWidget(angleYLabel);
        crossLayout->addWidget(angleYSpinBox);

        crossLayout->addStretch();
        crossSectionDock->setWidget(crossContents);
        addDockWidget(Qt::RightDockWidgetArea, crossSectionDock);

        // Create Drawing Tools Dock
        drawingToolsDock = new QDockWidget("Drawing Tools", this);
        drawingToolsDock->setMinimumWidth(300);
        QWidget* drawingContents = new QWidget();
        QVBoxLayout* drawingLayout = new QVBoxLayout(drawingContents);

        drawingLabel = new QLabel("<b>Drawing Tools Panel</b>");
        drawingLayout->addWidget(drawingLabel);
        drawingInfoLabel = new QLabel("Use the bottom toolbar for drawing controls");
        drawingLayout->addWidget(drawingInfoLabel);
        drawingLayout->addStretch();

        drawingToolsDock->setWidget(drawingContents);
        addDockWidget(Qt::RightDockWidgetArea, drawingToolsDock);

        networkManager = new QNetworkAccessManager(this);

        loadApiKeys();

        // Connect UI elements
        connect(sendButton, &QPushButton::clicked, this, &MainWindow::sendMessage);
        connect(chatInput, &QLineEdit::returnPressed, this, &MainWindow::sendMessage);

        // Connect cross-section dock widgets from UI
        connect(posXSpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), [this](double val) {
            renderer->planeX = val;
            renderer->update();
        });
        connect(posYSpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), [this](double val) {
            renderer->planeY = val;
            renderer->update();
        });
        connect(posZSpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), [this](double val) {
            renderer->planeZ = val;
            renderer->update();
        });
        connect(angleXSpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), [this](double val) {
            renderer->planeAngleX = val;
            renderer->update();
        });
        connect(angleYSpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), [this](double val) {
            renderer->planeAngleY = val;
            renderer->update();
        });
        crossSectionDock->hide();

        /* OLD CODE - Replaced by UI file
        crossSectionDock = new QDockWidget("Cross-Section Settings", this);
        crossSectionDock->setMinimumWidth(400);
        QWidget* dockContents = new QWidget();
        QVBoxLayout* dockLayout = new QVBoxLayout(dockContents);
        
        posXSlider = new QSlider(Qt::Horizontal);
        posXSlider->setRange(-10, 10);
        posXSlider->setValue(0);
        posXLabel = new QLabel("Position X: 0");
        
        posYSlider = new QSlider(Qt::Horizontal);
        posYSlider->setRange(-10, 10);
        posYSlider->setValue(0);
        posYLabel = new QLabel("Position Y: 0");
        
        posZSlider = new QSlider(Qt::Horizontal);
        posZSlider->setRange(-10, 10);
        posZSlider->setValue(0);
        posZLabel = new QLabel("Position Z: 0");
        
        angleXSlider = new QSlider(Qt::Horizontal);
        angleXSlider->setRange(-90, 90);
        angleXSlider->setValue(0);
        angleXLabel = new QLabel("Angle X: 0");
        
        angleYSlider = new QSlider(Qt::Horizontal);
        angleYSlider->setRange(0, 360);
        angleYSlider->setValue(0);
        angleYLabel = new QLabel("Angle Y: 0");

        connect(posXSlider, &QSlider::valueChanged, [this](int val) {
            renderer->planeX = val;
            posXLabel->setText(QString("Position X: %1").arg(val));
            renderer->update();
        });
        connect(posYSlider, &QSlider::valueChanged, [this](int val) {
            renderer->planeY = val;
            posYLabel->setText(QString("Position Y: %1").arg(val));
            renderer->update();
        });
        connect(posZSlider, &QSlider::valueChanged, [this](int val) {
            renderer->planeZ = val;
            posZLabel->setText(QString("Position Z: %1").arg(val));
            renderer->update();
        });
        connect(angleXSlider, &QSlider::valueChanged, [this](int val) {
            renderer->planeAngleX = val;
            angleXLabel->setText(QString("Angle X: %1").arg(val));
            renderer->update();
        });
        connect(angleYSlider, &QSlider::valueChanged, [this](int val) {
            renderer->planeAngleY = val;
            angleYLabel->setText(QString("Angle Y: %1").arg(val));
            renderer->update();
        });

        dockLayout->addWidget(posXLabel);
        dockLayout->addWidget(posXSlider);
        dockLayout->addWidget(posYLabel);
        dockLayout->addWidget(posYSlider);
        dockLayout->addWidget(posZLabel);
        dockLayout->addWidget(posZSlider);
        dockLayout->addWidget(angleXLabel);
        dockLayout->addWidget(angleXSlider);
        dockLayout->addWidget(angleYLabel);
        dockLayout->addWidget(angleYSlider);
        dockLayout->addStretch();
        
        */  // End of OLD cross-section code

        // Drawing controls dock - use UI file
        /*  OLD CODE
        drawingDock = new QDockWidget("Drawing Tools", this);
        drawingDock->setMinimumWidth(300);
        QWidget* drawingContents = new QWidget();
        QVBoxLayout* drawingLayout = new QVBoxLayout(drawingContents);
        
        QLabel* colorLabel = new QLabel("<b>Draw Color:</b>");
        QHBoxLayout* colorLayout = new QHBoxLayout();
        
        QPushButton* redBtn = new QPushButton();
        redBtn->setFixedSize(40, 40);
        redBtn->setStyleSheet("background-color: red; border: 2px solid black;");
        connect(redBtn, &QPushButton::clicked, [this]() { 
            renderer->setDrawColor(Qt::red); 
        });
        
        QPushButton* blueBtn = new QPushButton();
        blueBtn->setFixedSize(40, 40);
        blueBtn->setStyleSheet("background-color: blue; border: 2px solid black;");
        connect(blueBtn, &QPushButton::clicked, [this]() { 
            renderer->setDrawColor(Qt::blue); 
        });
        
        QPushButton* greenBtn = new QPushButton();
        greenBtn->setFixedSize(40, 40);
        greenBtn->setStyleSheet("background-color: green; border: 2px solid black;");
        connect(greenBtn, &QPushButton::clicked, [this]() { 
            renderer->setDrawColor(Qt::green); 
        });
        
        QPushButton* yellowBtn = new QPushButton();
        yellowBtn->setFixedSize(40, 40);
        yellowBtn->setStyleSheet("background-color: yellow; border: 2px solid black;");
        connect(yellowBtn, &QPushButton::clicked, [this]() { 
            renderer->setDrawColor(Qt::yellow); 
        });
        
        QPushButton* blackBtn = new QPushButton();
        blackBtn->setFixedSize(40, 40);
        blackBtn->setStyleSheet("background-color: black; border: 2px solid white;");
        connect(blackBtn, &QPushButton::clicked, [this]() { 
            renderer->setDrawColor(Qt::black); 
        });
        
        QPushButton* whiteBtn = new QPushButton();
        whiteBtn->setFixedSize(40, 40);
        whiteBtn->setStyleSheet("background-color: white; border: 2px solid black;");
        connect(whiteBtn, &QPushButton::clicked, [this]() { 
            renderer->setDrawColor(Qt::white); 
        });
        
        colorLayout->addWidget(redBtn);
        colorLayout->addWidget(blueBtn);
        colorLayout->addWidget(greenBtn);
        colorLayout->addWidget(yellowBtn);
        colorLayout->addWidget(blackBtn);
        colorLayout->addWidget(whiteBtn);
        colorLayout->addStretch();
        
        QLabel* widthLabel = new QLabel("<b>Pen Width: 3</b>");
        QSlider* widthSlider = new QSlider(Qt::Horizontal);
        widthSlider->setRange(1, 15);
        widthSlider->setValue(3);
        connect(widthSlider, &QSlider::valueChanged, [this, widthLabel](int val) {
            renderer->setDrawWidth(val);
            widthLabel->setText(QString("<b>Pen Width: %1</b>").arg(val));
        });
        
        QHBoxLayout* undoRedoLayout = new QHBoxLayout();
        
        QPushButton* undoBtn = new QPushButton("↶ Undo");
        undoBtn->setToolTip("Undo last action (Ctrl+Z)");
        connect(undoBtn, &QPushButton::clicked, [this]() {
            renderer->undo();
        });
        
        QPushButton* redoBtn = new QPushButton("↷ Redo");
        redoBtn->setToolTip("Redo last action (Ctrl+Y)");
        connect(redoBtn, &QPushButton::clicked, [this]() {
            renderer->redo();
        });
        
        undoRedoLayout->addWidget(undoBtn);
        undoRedoLayout->addWidget(redoBtn);
        
        QPushButton* clearDrawBtn = new QPushButton("Clear All Drawings");
        connect(clearDrawBtn, &QPushButton::clicked, [this]() {
            renderer->clearDrawings();
        });
        
        QPushButton* clearScreenBtn = new QPushButton("🗑️ Clear Screen (Shapes + Drawings)");
        clearScreenBtn->setStyleSheet("background-color: #ff6b6b; color: white; font-weight: bold;");
        connect(clearScreenBtn, &QPushButton::clicked, [this]() {
            QMessageBox::StandardButton reply;
            reply = QMessageBox::question(this, "Clear Screen", 
                "Remove ALL shapes and drawings?",
                QMessageBox::Yes | QMessageBox::No);
            if (reply == QMessageBox::Yes) {
                renderer->clearScreen();
            }
        });
        
        QPushButton* toggleDrawBtn = new QPushButton("Toggle Drawing Mode");
        toggleDrawBtn->setCheckable(true);
        connect(toggleDrawBtn, &QPushButton::clicked, [this, toggleDrawBtn]() {
            renderer->toggleDrawingMode();
            toggleDrawBtn->setChecked(renderer->drawingMode);
        });
        
        drawingLayout->addWidget(colorLabel);
        drawingLayout->addLayout(colorLayout);
        drawingLayout->addSpacing(10);
        drawingLayout->addWidget(widthLabel);
        drawingLayout->addWidget(widthSlider);
        drawingLayout->addSpacing(10);
        drawingLayout->addWidget(toggleDrawBtn);
        drawingLayout->addLayout(undoRedoLayout);
        drawingLayout->addWidget(clearDrawBtn);
        drawingLayout->addSpacing(10);
        drawingLayout->addWidget(clearScreenBtn);
        drawingLayout->addStretch();
        
        */  // End of OLD drawing dock code
        drawingToolsDock->hide();

        // Bottom toolbar for drawing tools
        bottomToolbar = new QToolBar("Drawing Tools", this);
        bottomToolbar->setMovable(false);
        addToolBar(Qt::BottomToolBarArea, bottomToolbar);

        penAction = bottomToolbar->addAction("✏️ Pen");
        penAction->setCheckable(true);
        penAction->setChecked(true);
        penAction->setToolTip("Freehand drawing (1)");
        penAction->setShortcut(QKeySequence(Qt::Key_1));
        connect(penAction, &QAction::triggered, [this]() {
            renderer->setDrawTool(DrawStroke::PEN);
        });

        lineAction = bottomToolbar->addAction("📏 Line");
        lineAction->setCheckable(true);
        lineAction->setToolTip("Draw straight line (2)");
        lineAction->setShortcut(QKeySequence(Qt::Key_2));
        connect(lineAction, &QAction::triggered, [this]() {
            renderer->setDrawTool(DrawStroke::LINE);
        });

        rectAction = bottomToolbar->addAction("⬜ Rectangle");
        rectAction->setCheckable(true);
        rectAction->setToolTip("Draw rectangle (3)");
        rectAction->setShortcut(QKeySequence(Qt::Key_3));
        connect(rectAction, &QAction::triggered, [this]() {
            renderer->setDrawTool(DrawStroke::RECTANGLE);
        });

        circleAction = bottomToolbar->addAction("⭕ Circle");
        circleAction->setCheckable(true);
        circleAction->setToolTip("Draw circle/ellipse (4)");
        circleAction->setShortcut(QKeySequence(Qt::Key_4));
        connect(circleAction, &QAction::triggered, [this]() {
            renderer->setDrawTool(DrawStroke::CIRCLE);
        });

        eraserAction = bottomToolbar->addAction("🧹 Eraser");
        eraserAction->setCheckable(true);
        eraserAction->setToolTip("Erase drawings (5)");
        eraserAction->setShortcut(QKeySequence(Qt::Key_5));
        connect(eraserAction, &QAction::triggered, [this]() {
            renderer->setDrawTool(DrawStroke::ERASER);
        });
        
        QActionGroup* toolGroup = new QActionGroup(this);
        toolGroup->addAction(penAction);
        toolGroup->addAction(lineAction);
        toolGroup->addAction(rectAction);
        toolGroup->addAction(circleAction);
        toolGroup->addAction(eraserAction);
        
        bottomToolbar->addSeparator();
        
        QWidget* colorWidget = new QWidget();
        QHBoxLayout* colorToolbarLayout = new QHBoxLayout(colorWidget);
        colorToolbarLayout->setContentsMargins(5, 0, 5, 0);
        colorToolbarLayout->setSpacing(3);

        colorLabelToolbar = new QLabel("Color:");
        colorToolbarLayout->addWidget(colorLabelToolbar);
        
        auto addColorButton = [&](QColor color, QString name) {
            QPushButton* btn = new QPushButton();
            btn->setFixedSize(30, 30);
            btn->setStyleSheet(QString("background-color: %1; border: 2px solid #333;").arg(color.name()));
            btn->setToolTip(name);
            connect(btn, &QPushButton::clicked, [this, color]() {
                renderer->setDrawColor(color);
            });
            colorToolbarLayout->addWidget(btn);
        };
        
        addColorButton(Qt::red, "Red");
        addColorButton(Qt::blue, "Blue");
        addColorButton(Qt::green, "Green");
        addColorButton(Qt::yellow, "Yellow");
        addColorButton(Qt::magenta, "Magenta");
        addColorButton(Qt::cyan, "Cyan");
        addColorButton(Qt::black, "Black");
        addColorButton(Qt::white, "White");
        
        bottomToolbar->addWidget(colorWidget);
        
        bottomToolbar->addSeparator();
        
        QWidget* widthWidget = new QWidget();
        QHBoxLayout* widthToolbarLayout = new QHBoxLayout(widthWidget);
        widthToolbarLayout->setContentsMargins(5, 0, 5, 0);

        widthLabelToolbar = new QLabel("Width:");
        widthToolbarLayout->addWidget(widthLabelToolbar);
        
        QSpinBox* widthSpinBox = new QSpinBox();
        widthSpinBox->setRange(1, 15);
        widthSpinBox->setValue(3);
        widthSpinBox->setSuffix("px");
        widthSpinBox->setFixedWidth(70);
        connect(widthSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), [this](int val) {
            renderer->setDrawWidth(val);
        });
        widthToolbarLayout->addWidget(widthSpinBox);
        
        bottomToolbar->addWidget(widthWidget);
        
        bottomToolbar->addSeparator();

        undoToolbarAction = bottomToolbar->addAction("↶ Undo");
        undoToolbarAction->setToolTip("Undo (Ctrl+Z)");
        undoToolbarAction->setShortcut(QKeySequence::Undo);
        connect(undoToolbarAction, &QAction::triggered, [this]() {
            renderer->undo();
        });

        redoToolbarAction = bottomToolbar->addAction("↷ Redo");
        redoToolbarAction->setToolTip("Redo (Ctrl+Y)");
        redoToolbarAction->setShortcut(QKeySequence::Redo);
        connect(redoToolbarAction, &QAction::triggered, [this]() {
            renderer->redo();
        });

        // Menus
        shapeMenu = menuBar()->addMenu("&Shapes");
        addCubeAction = shapeMenu->addAction("Add Cube", [this]() { renderer->addCube(); });
        addPyramidAction = shapeMenu->addAction("Add Pyramid", [this]() { renderer->addPyramid(); });
        addSphereAction = shapeMenu->addAction("Add Sphere", [this]() { renderer->addSphere(); });
        shapeMenu->addSeparator();

        selectNextAction = shapeMenu->addAction("Select Next Shape", renderer, &Renderer::selectNextShape);
        selectNextAction->setShortcut(QKeySequence(Qt::Key_Tab));
        selectPrevAction = shapeMenu->addAction("Select Previous Shape", renderer, &Renderer::selectPrevShape);
        selectPrevAction->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_Tab));

        shapeMenu->addSeparator();
        clearShapesAction = shapeMenu->addAction("Clear All Shapes", renderer, &Renderer::clearShapes);
        clearShapesAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_C));
        clearScreenAction = shapeMenu->addAction("Clear Screen (Shapes + Drawings)", renderer, &Renderer::clearScreen);
        clearScreenAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C));

        viewMenu = menuBar()->addMenu("&View");
        crossAction = viewMenu->addAction("Toggle Cross-Section", this, &MainWindow::toggleCrossSection);
        crossAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_X));
        aiAction = viewMenu->addAction("Toggle AI Chat", this, &MainWindow::toggleAIChat);
        aiAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_I));
        drawDockAction = viewMenu->addAction("Toggle Drawing Tools", this, &MainWindow::toggleDrawingDock);
        drawDockAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_P));
        viewMenu->addSeparator();
        drawModeAction = viewMenu->addAction("Toggle Drawing Mode", renderer, &Renderer::toggleDrawingMode);
        drawModeAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_D));

        undoAction = viewMenu->addAction("Undo", renderer, &Renderer::undo);
        undoAction->setShortcut(QKeySequence::Undo);

        redoAction = viewMenu->addAction("Redo", renderer, &Renderer::redo);
        redoAction->setShortcut(QKeySequence::Redo);

        viewMenu->addSeparator();

        clearDrawAction = viewMenu->addAction("Clear Drawings", renderer, &Renderer::clearDrawings);
        clearDrawAction->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_D));
        viewMenu->addSeparator();
        gridAction = viewMenu->addAction("Toggle Grid", renderer, &Renderer::toggleGrid);
        gridAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_G));
        themeAction = viewMenu->addAction("Toggle Theme", renderer, &Renderer::toggleTheme);
        themeAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_T));

        // Settings menu
        settingsMenu = menuBar()->addMenu("&Settings");
        setApiKeyAction = settingsMenu->addAction("Set OpenRouter API Key...");
        connect(setApiKeyAction, &QAction::triggered, [this]() {
            bool ok;
            QString newKey = QInputDialog::getText(this, translate("api_key_title"),
                translate("api_key_prompt"),
                QLineEdit::Password, apiKey, &ok);
            if (ok && !newKey.isEmpty()) {
                apiKey = newKey;
                QSettings settings("GeometryViz", "AI");
                settings.setValue("openrouter_api_key", apiKey);
                QMessageBox::information(this, translate("success"), translate("api_key_updated"));
            }
        });

        // Language submenu
        QMenu* languageMenu = settingsMenu->addMenu(translate("language"));
        QAction* englishAction = languageMenu->addAction(translate("english"));
        connect(englishAction, &QAction::triggered, [this]() {
            qDebug() << "Switching to English";
            currentLanguage = ENGLISH;
            saveLanguageSettings();
            retranslateUI();
        });
        QAction* ukrainianAction = languageMenu->addAction(translate("ukrainian"));
        connect(ukrainianAction, &QAction::triggered, [this]() {
            qDebug() << "Switching to Ukrainian";
            currentLanguage = UKRAINIAN;
            saveLanguageSettings();
            retranslateUI();
        });

        resize(1400, 800);

        QSettings settings("GeometryViz", "State");
        renderer->loadState(settings);

        posXSpinBox->setValue(renderer->planeX);
        posYSpinBox->setValue(renderer->planeY);
        posZSpinBox->setValue(renderer->planeZ);
        angleXSpinBox->setValue(renderer->planeAngleX);
        angleYSpinBox->setValue(renderer->planeAngleY);

        if (renderer->crossSectionEnabled) {
            crossSectionDock->show();
        }

        // Load and apply language settings
        loadLanguageSettings();
        retranslateUI();
    }

    ~MainWindow() {
        QSettings settings("GeometryViz", "State");
        renderer->saveState(settings);
    }

    void toggleCrossSection() {
        renderer->toggleCrossSection();
        if (renderer->crossSectionEnabled) {
            crossSectionDock->show();
        } else {
            crossSectionDock->hide();
        }
    }

    void toggleAIChat() {
        aiChatDock->setVisible(!aiChatDock->isVisible());
    }

    void toggleDrawingDock() {
        drawingToolsDock->setVisible(!drawingToolsDock->isVisible());
    }
};

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    MainWindow window;
    window.show();
    return app.exec();
}

#include "main.moc"
