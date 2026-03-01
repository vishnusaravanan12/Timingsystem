// import 'package:flutter/material.dart';
// import 'package:intl/intl.dart'; // Make sure this import is included
// import '../repo/api_service.dart';
// import '../model/userdatamodel.dart';

// class UserDetails extends StatefulWidget {
//   const UserDetails({super.key});

//   @override
//   State<UserDetails> createState() => _UserDetailsState();
// }

// class _UserDetailsState extends State<UserDetails> {
//   late Future<FetchUserData> futureTimers;
//   final ApiService apiService = ApiService();

//   @override
//   void initState() {
//     super.initState();
//     futureTimers = apiService.getDataFromAPI();
//   }

//   // Define the DateFormat function to format DateTime
//   String formatDateddmmyy(DateTime date) {
//     return DateFormat('dd-MM-yy').format(date);
//   }

//   // Function to format seconds into HH:MM:SS
//   String formatDuration(double seconds) {
//     int totalSeconds = seconds.toInt(); // Convert double to int

//     int hours = totalSeconds ~/ 3600;
//     int minutes = (totalSeconds % 3600) ~/ 60;
//     int remainingSeconds = totalSeconds % 60;

//     return '${_twoDigitFormat(hours)}:${_twoDigitFormat(minutes)}:${_twoDigitFormat(remainingSeconds)}';
//   }

//   // Helper function to ensure two-digit formatting for numbers
//   String _twoDigitFormat(int value) {
//     return value.toString().padLeft(2, '0');
//   }

//   @override
//   Widget build(BuildContext context) {
//     return Scaffold(
//       appBar: AppBar(title: const Text('Xi Timer')),
//       body: FutureBuilder<FetchUserData>(
//         future: futureTimers,
//         builder: (context, snapshot) {
//           if (snapshot.connectionState == ConnectionState.waiting) {
//             return const Center(child: CircularProgressIndicator());
//           } else if (snapshot.hasError) {
//             return Center(
//               child: Text(
//                 'Error: ${snapshot.error}',
//                 style: const TextStyle(color: Colors.red, fontSize: 18),
//                 textAlign: TextAlign.center,
//               ),
//             );
//           } else if (!snapshot.hasData || snapshot.data!.data.isEmpty) {
//             return const Center(child: Text('No data found'));
//           } else {
//             return ListView.builder(
//               padding: const EdgeInsets.all(12),
//               itemCount: snapshot.data!.data.length,
//               itemBuilder: (context, index) {
//                 final timer = snapshot.data!.data[index];

//                 return Card(
//                   margin: const EdgeInsets.symmetric(vertical: 8),
//                   color: Colors.white,
//                   elevation: 3,
//                   shape: RoundedRectangleBorder(
//                     borderRadius: BorderRadius.circular(12),
//                   ),
//                   child: Padding(
//                     padding: const EdgeInsets.all(14.0),
//                     child: Column(
//                       crossAxisAlignment: CrossAxisAlignment.start,
//                       children: [
//                         Text(
//                           'Timer ID: ${timer.timerId}',
//                           style: const TextStyle(
//                             fontSize: 30,
//                             fontWeight: FontWeight.bold,
//                             color: Colors.indigo,
//                           ),
//                         ),
//                         const SizedBox(height: 10),

//                         // Show duration as HH:MM:SS even before clicking on the ExpansionTile
//                         _buildDurationTile(timer),
//                       ],
//                     ),
//                   ),
//                 );
//               },
//             );
//           }
//         },
//       ),
//     );
//   }

//   // Modify _buildDurationTile to create one large collapsible section for all fields
//   Widget _buildDurationTile(Datum timer) {
//     return ExpansionTile(
//       title: Text(
//         'Duration: ${formatDuration(timer.durationMs)}', // Show duration in HH:MM:SS format
//         style: const TextStyle(fontSize: 30, fontWeight: FontWeight.bold),
//       ),
//       childrenPadding: const EdgeInsets.symmetric(
//         vertical: 1.5,
//         horizontal: 12.0,
//       ), // Reduced padding
//       children: [
//         _buildInfoTile(
//           label: "Start",
//           value: formatDuration(
//             timer.startTime,
//           ), // Format start time to HH:MM:SS
//         ),
//         _buildInfoTile(
//           label: "End",
//           value: formatDuration(timer.endTime), // Format end time to HH:MM:SS
//         ),
//         _buildInfoTile(
//           label: "Created",
//           value: formatDateddmmyy(timer.createdDate),
//         ),
//         _buildInfoTile(
//           label: "Modified",
//           value:
//               timer.modifiedDate != null
//                   ? formatDateddmmyy(DateTime.parse(timer.modifiedDate))
//                   : "N/A",
//         ),
//       ],
//     );
//   }

//   // Modify _buildInfoTile to style the information shown
//   Widget _buildInfoTile({required String label, required String value}) {
//     return Padding(
//       padding: const EdgeInsets.symmetric(
//         vertical: 1.0,
//       ), // Reduced vertical padding
//       child: ListTile(
//         title: Text(
//           label,
//           style: const TextStyle(
//             fontSize: 22,
//             fontWeight: FontWeight.w600,
//           ), // Increased font size
//         ),
//         subtitle: Text(
//           value,
//           style: const TextStyle(fontSize: 20), // Increased font size
//         ),
//       ),
//     );
//   }
// } // this is ok to reduce gap furthur working on it

import 'package:flutter/material.dart';
import 'package:intl/intl.dart'; // Make sure this import is included
import '../repo/api_service.dart';
import '../model/userdatamodel.dart';
import 'chart.dart';

class UserDetails extends StatefulWidget {
  const UserDetails({super.key});

  @override
  State<UserDetails> createState() => _UserDetailsState();
}

class _UserDetailsState extends State<UserDetails> {
  late Future<FetchUserData> futureTimers;
  final ApiService apiService = ApiService();

  @override
  void initState() {
    super.initState();
    futureTimers = apiService.getDataFromAPI();
  }

  // Define the DateFormat function to format DateTime
  String formatDateddmmyy(DateTime date) {
    return DateFormat('dd-MM-yy').format(date);
  }

  // Function to format seconds into HH:MM:SS
  String formatDuration(double seconds) {
    int totalSeconds = seconds.toInt(); // Convert double to int

    int hours = totalSeconds ~/ 3600;
    int minutes = (totalSeconds % 3600) ~/ 60;
    int remainingSeconds = totalSeconds % 60;

    return '${_twoDigitFormat(hours)}:${_twoDigitFormat(minutes)}:${_twoDigitFormat(remainingSeconds)}';
  }

  // Helper function to ensure two-digit formatting for numbers
  String _twoDigitFormat(int value) {
    return value.toString().padLeft(2, '0');
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: const Text('Xi Timer'),
        actions: [
          IconButton(
            onPressed: () {
              Navigator.push(
                context,
                MaterialPageRoute(builder: (context) => MyHomePage()),
              );
            },
            icon: Icon(Icons.analytics),
          ),
        ],
      ),
      body: FutureBuilder<FetchUserData>(
        future: futureTimers,
        builder: (context, snapshot) {
          if (snapshot.connectionState == ConnectionState.waiting) {
            return const Center(child: CircularProgressIndicator());
          } else if (snapshot.hasError) {
            return Center(
              child: Text(
                'Error: ${snapshot.error}',
                style: const TextStyle(color: Colors.red, fontSize: 18),
                textAlign: TextAlign.center,
              ),
            );
          } else if (!snapshot.hasData || snapshot.data!.data.isEmpty) {
            return const Center(child: Text('No data found'));
          } else {
            return ListView.builder(
              padding: const EdgeInsets.all(12),
              itemCount: snapshot.data!.data.length,
              itemBuilder: (context, index) {
                final timer = snapshot.data!.data[index];

                return Card(
                  margin: const EdgeInsets.symmetric(vertical: 8),
                  color: Colors.white,
                  elevation: 3,
                  shape: RoundedRectangleBorder(
                    borderRadius: BorderRadius.circular(12),
                  ),
                  child: Padding(
                    padding: const EdgeInsets.all(14.0),
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: [
                        Text(
                          'Trail: ${timer.timerId}',
                          style: const TextStyle(
                            fontSize: 30,
                            fontWeight: FontWeight.bold,
                            color: Colors.indigo,
                          ),
                        ),
                        const SizedBox(height: 10),

                        // Show duration as HH:MM:SS even before clicking on the ExpansionTile
                        _buildDurationTile(timer),
                      ],
                    ),
                  ),
                );
              },
            );
          }
        },
      ),
    );
  }

  // Modify _buildDurationTile to create one large collapsible section for all fields

  Widget _buildDurationTile(Datum timer) {
    return ExpansionTile(
      title: Text(
        'Duration: ${formatDuration(timer.durationMs)}',
        style: const TextStyle(fontSize: 30, fontWeight: FontWeight.bold),
      ),
      childrenPadding: const EdgeInsets.symmetric(
        vertical: 2.0,
        horizontal: 12.0,
      ),
      children: [
        _buildInfoTile(label: "Start", value: formatDuration(timer.startTime)),
        _buildInfoTile(label: "End", value: formatDuration(timer.endTime)),
        _buildInfoTile(
          label: "Created",
          value: formatDateddmmyy(timer.createdDate),
        ),
        _buildInfoTile(
          label: "Modified",
          value:
              timer.modifiedDate != null
                  ? formatDateddmmyy(DateTime.parse(timer.modifiedDate))
                  : "N/A",
        ),
      ],
    );
  }

  // Modify _buildInfoTile to style the information shown
  Widget _buildInfoTile({required String label, required String value}) {
    return Padding(
      padding: const EdgeInsets.symmetric(vertical: 2.0),
      child: Row(
        mainAxisAlignment: MainAxisAlignment.spaceBetween,
        children: [
          Text(
            "$label:",
            style: const TextStyle(fontSize: 20, fontWeight: FontWeight.w600),
          ),
          Text(
            value,
            style: const TextStyle(fontSize: 20, fontWeight: FontWeight.w400),
          ),
        ],
      ),
    );
  }
}
