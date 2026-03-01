import 'package:flutter/material.dart';
import 'package:syncfusion_flutter_charts/charts.dart'; // Import Syncfusion chart library

class MyHomePage extends StatelessWidget {
  // Accepting timerId (or other data) from UserDetails screen

  MyHomePage();

  @override
  Widget build(BuildContext context) {
    // Placeholder data for the chart. Replace this with your actual data fetching logic.
    final List<ChartData> chartData = [
      ChartData(22 - 04 - 25, 1.03),
      ChartData(26 - 04 - 25, 2.10),
      ChartData(26 - 04 - 25, 3.01),
      ChartData(26 - 04 - 25, 1.09),
      ChartData(26 - 04 - 25, 0.07),
    ];

    return Scaffold(
      appBar: AppBar(title: const Text('Chart View')),
      body: Center(
        child: SfCartesianChart(
          series: <CartesianSeries>[
            LineSeries<ChartData, int>(
              dataSource: chartData,
              xValueMapper: (ChartData data, _) => data.x,
              yValueMapper: (ChartData data, _) => data.y,
            ),
          ],
        ),
      ),
    );
  }
}

class ChartData {
  ChartData(this.x, this.y);
  final int x;
  final double y;
}
